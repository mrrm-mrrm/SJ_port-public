// [DR-1.0.1 #34] host.picture (TA-1.0.1.1 §8; coding plan CP_34 §4): §4.1's picture rectangle,
// the 6-to-8-bit table against SJ_decomp tools/dosbox_ctl.py's render_mode13, and the picture's
// state through a headless host. The lifecycle case leaves shot.png, shot.idx and shot.pal in
// its scratch folder for the plan's oracle check (V3).
#include "host/host.h"
#include "host/host_test.h" // [DR-1.0.1 #381] host_test_window

#include <stdio.h>
#include <string.h>

#include "utest.h"

#ifndef SJPORT_TEST_SCRATCH
#error "SJPORT_TEST_SCRATCH names the test's scratch folder (tests/CMakeLists.txt)"
#endif

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// ------------------------------------------------------------------------------ picture_rect

typedef struct RectCase {
    int out_w, out_h;
    int x, y, w, h;
} RectCase;

// Computed from TA-1.0.1.1 §4.1's formula; negative sizes are taken as 0.
static const RectCase rect_cases[] = {
    {320, 240, 0, 0, 320, 240},
    {1280, 960, 0, 0, 1280, 960},
    {1920, 1080, 240, 0, 1440, 1080},
    {1366, 768, 171, 0, 1024, 768},
    {1000, 1000, 0, 125, 1000, 750},
    {321, 240, 0, 0, 320, 240},
    {320, 241, 0, 0, 320, 240},
    {800, 601, 0, 0, 800, 600},
    {3840, 2160, 480, 0, 2880, 2160},
    {2560, 1600, 213, 0, 2133, 1600},
    {1, 1, 0, 0, 1, 0},
    {0, 0, 0, 0, 0, 0},
    {640, 0, 320, 0, 0, 0},
    {-5, 100, 0, 50, 0, 0},
};

UTEST(picture_rect, sizes)
{
    int count = (int)(sizeof rect_cases / sizeof rect_cases[0]);
    ASSERT_EQ(count, 14);
    for (int i = 0; i < count; i++) {
        const RectCase *c = &rect_cases[i];
        char msg[64];
        snprintf(msg, sizeof msg, "output %d x %d", c->out_w, c->out_h);
        HostRect r = host_picture_rect(c->out_w, c->out_h);
        EXPECT_EQ_MSG(r.x, c->x, msg);
        EXPECT_EQ_MSG(r.y, c->y, msg);
        EXPECT_EQ_MSG(r.w, c->w, msg);
        EXPECT_EQ_MSG(r.h, c->h, msg);
    }
}

UTEST(picture_rect, properties)
{
    int count = 0;
    for (int ow = 1; ow <= 2000; ow += 7) {
        for (int oh = 1; oh <= 2000; oh += 7) {
            HostRect r = host_picture_rect(ow, oh);
            count++;
            char msg[64];
            snprintf(msg, sizeof msg, "output %d x %d", ow, oh);
            // Inside the output, one side filling it, 4:3 to the pixel, centred.
            ASSERT_TRUE_MSG(r.w >= 0 && r.h >= 0 && r.x >= 0 && r.y >= 0, msg);
            ASSERT_TRUE_MSG(r.x + r.w <= ow && r.y + r.h <= oh, msg);
            ASSERT_TRUE_MSG(r.w == ow || r.h == oh, msg);
            int skew = 3 * r.w - 4 * r.h;
            ASSERT_TRUE_MSG(skew >= -3 && skew <= 3, msg);
            ASSERT_EQ_MSG(r.x, (ow - r.w) / 2, msg);
            ASSERT_EQ_MSG(r.y, (oh - r.h) / 2, msg);
        }
    }
    ASSERT_EQ(count, 286 * 286);
}

// ---------------------------------------------------------------------------------- dac_table

// render_mode13's palette values for a 6-bit DAC: [min(255, int(v * (255.0 / 63))) for v in
// range(64)].
static const uint8_t render_mode13_values[64] = {
    0,   4,   8,   12,  16,  20,  24,  28,  32,  36,  40,  44,  48,  52,  56,  60,
    64,  68,  72,  76,  80,  85,  89,  93,  97,  101, 105, 109, 113, 117, 121, 125,
    129, 133, 137, 141, 145, 149, 153, 157, 161, 165, 170, 174, 178, 182, 186, 190,
    194, 198, 202, 206, 210, 214, 218, 222, 226, 230, 234, 238, 242, 246, 250, 255};

UTEST(dac_table, render_mode13)
{
    int sum = 0;
    for (int v = 0; v < 64; v++) {
        sum += render_mode13_values[v];
    }
    ASSERT_EQ(sum, 8130);
    for (int v = 0; v < 64; v++) {
        char msg[32];
        snprintf(msg, sizeof msg, "component %d", v);
        int expected = render_mode13_values[v];
        EXPECT_EQ_MSG((int)host_dac_rgb8((uint8_t)v), expected, msg);
        // Only the low 6 bits count.
        EXPECT_EQ_MSG((int)host_dac_rgb8((uint8_t)(v | 0x40)), expected, msg);
        EXPECT_EQ_MSG((int)host_dac_rgb8((uint8_t)(v | 0x80)), expected, msg);
        EXPECT_EQ_MSG((int)host_dac_rgb8((uint8_t)(v | 0xC0)), expected, msg);
    }
    // TA's floor(v * 255 / 63), not the bit replication v << 2 | v >> 4 (65 at v = 16).
    EXPECT_EQ((int)host_dac_rgb8(16), 64);
    EXPECT_NE((int)host_dac_rgb8(16), (16 << 2) | (16 >> 4));
}

// --------------------------------------------------------------------------- picture_headless

static bool all_zero(const uint8_t *p, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        if (p[i] != 0) {
            return false;
        }
    }
    return true;
}

static uint32_t be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

// The only case that changes host's state, so the order of cases does not matter.
UTEST(picture_headless, lifecycle)
{
    // The screen copy and the DAC start at 0, before and after host_init.
    ASSERT_TRUE(host_screen() != NULL);
    ASSERT_TRUE(host_dac() != NULL);
    ASSERT_TRUE(all_zero(host_screen(), 64000));
    ASSERT_TRUE(all_zero(host_dac(), 768));
    ASSERT_TRUE(host_init(true));
    ASSERT_TRUE(all_zero(host_screen(), 64000));
    ASSERT_TRUE(all_zero(host_dac(), 768));
    // [DR-1.0.1 #381] host_init creates the window hidden (host.h): shown by host_show_window
    // below.
    HostTestWindow window;
    ASSERT_TRUE(host_test_window(&window));
    EXPECT_FALSE(window.shown);

    // Every index occurs; the copy is what was presented, also when presented from itself.
    static uint8_t pattern[64000];
    for (int i = 0; i < 64000; i++) {
        pattern[i] = (uint8_t)(i + i / 320);
    }
    ASSERT_FALSE(all_zero(pattern, sizeof pattern));
    host_present(pattern);
    ASSERT_EQ(memcmp(host_screen(), pattern, sizeof pattern), 0);
    host_present(host_screen());
    ASSERT_EQ(memcmp(host_screen(), pattern, sizeof pattern), 0);

    // Components 0-255 in turn: every 6-bit value, and values above 63 that keep their low bits.
    static uint8_t pal[768];
    int above = 0;
    for (int i = 0; i < 768; i++) {
        pal[i] = (uint8_t)i;
        above += pal[i] > 63;
    }
    ASSERT_GT(above, 0);
    host_set_dac(0, 256, pal);
    for (int i = 0; i < 768; i++) {
        ASSERT_EQ((int)host_dac()[i], pal[i] & 0x3F);
    }

    // The index wraps: entries 255 and 0.
    static const uint8_t two[6] = {1, 2, 3, 0x44, 0x45, 0x46};
    uint8_t before[768];
    memcpy(before, host_dac(), sizeof before);
    host_set_dac(255, 2, two);
    EXPECT_EQ((int)host_dac()[255 * 3 + 0], 1);
    EXPECT_EQ((int)host_dac()[255 * 3 + 1], 2);
    EXPECT_EQ((int)host_dac()[255 * 3 + 2], 3);
    EXPECT_EQ((int)host_dac()[0], 4);
    EXPECT_EQ((int)host_dac()[1], 5);
    EXPECT_EQ((int)host_dac()[2], 6);
    EXPECT_EQ(memcmp(host_dac() + 3, before + 3, 254 * 3), 0);

    // No count, nothing written.
    memcpy(before, host_dac(), sizeof before);
    host_set_dac(10, 0, two);
    host_set_dac(10, -1, two);
    EXPECT_EQ(memcmp(host_dac(), before, sizeof before), 0);

    // [DR-1.0.1 #38] The dummy driver gives the window focus when it is shown: one focus gain with
    // the lock flags (TA-1.0.1.1 §4.1, amended 2026-11-03), then no input.
    HostInput input;
    host_show_window();
    bool gained = host_next_input(&input);
    EXPECT_TRUE(gained);
    EXPECT_TRUE(gained && input.kind == HOST_FOCUS_GAINED && input.locks == host_lock_flags());
    EXPECT_FALSE(host_next_input(&input));

    // The shot: a 320 x 200 PNG of bit depth 8, RGB or RGBA.
    ASSERT_TRUE(host_make_dirs(SJPORT_TEST_SCRATCH));
    ASSERT_TRUE(host_save_shot(SJPORT_TEST_SCRATCH "/shot.png"));
    size_t size = 0;
    uint8_t *png = host_load_file(SJPORT_TEST_SCRATCH "/shot.png", &size);
    ASSERT_TRUE(png != NULL);
    ASSERT_GE((int)size, 33);
    static const uint8_t signature[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    EXPECT_EQ(memcmp(png, signature, sizeof signature), 0);
    EXPECT_EQ(memcmp(png + 12, "IHDR", 4), 0);
    EXPECT_EQ((int)be32(png + 16), 320);
    EXPECT_EQ((int)be32(png + 20), 200);
    EXPECT_EQ((int)png[24], 8);
    EXPECT_TRUE(png[25] == 2 || png[25] == 6);
    host_free(png);
    // The indices and DAC the shot shows, for render_mode13 (V3).
    ASSERT_TRUE(host_save_file(SJPORT_TEST_SCRATCH "/shot.idx", host_screen(), 64000));
    ASSERT_TRUE(host_save_file(SJPORT_TEST_SCRATCH "/shot.pal", host_dac(), 768));
    // A shot into a missing folder fails.
    EXPECT_FALSE(host_save_shot(SJPORT_TEST_SCRATCH "/missing/shot.png"));

    // The screen copy and the DAC live for the process.
    uint8_t dac[768];
    memcpy(dac, host_dac(), sizeof dac);
    host_shutdown();
    ASSERT_TRUE(host_init(true));
    EXPECT_EQ(memcmp(host_screen(), pattern, sizeof pattern), 0);
    EXPECT_EQ(memcmp(host_dac(), dac, sizeof dac), 0);
    host_shutdown();
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

UTEST_MAIN()
