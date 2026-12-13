// [DR-1.0.1 #163] space.particles (TA-1.0.1.6 §4.6, §8, AD-6, AD-8; GD-1.0.1 RL-1, RL-4, RL-8;
// coding plan CP_163 §4): game/space's dust, streaks and debris, space_dust_update,
// space_dust_draw, jam_streaks_update, jam_streaks_draw, debris_spawn, debris_drift_update and
// debris_bounce_update, and sf3_frame.c's speed_text (SJ_decomp src/sf3/CODE_09FC.c, CODE_0BC5.c,
// CODE_04E5.c and SF3's disassembly; docs/game/sf3-navigation.md "The view's effects", "Quirks";
// CP_163 C-1 to C-9's readings written in as literals).
//
// Every case starts from the program image (begin) ([maintenance #389] no hook), a 320 x 200 target
// current and filled EEh, and g_view_rect at (8, 7)-(A7h, 8Eh). The rule functions' rows run on tw,
// a World apart from g_world, ts, a scene state apart from g_sf3, td, a dust array apart from both,
// and rng, a stream apart from g_rand whose seed the test finds with its own Borland generator so
// that the named draws give the named rolls; each row checks the stream after by that generator and
// ends asserting g_world (every byte 5Ah), g_sf3 and g_rand unchanged (RF-1). The drawers' rows set
// g_world and g_sf3 themselves. The expected values are CP_163's literals and the sine table's
// entries ([0] 0, [35] 873, [75] 1819, [181] 3670, [221] 4002, [256] 4096: SJ_decomp
// src/common/fixmath.c); nothing expected is computed by src/.
//
// Built a second time with SPACE_PARTICLES_EXITS as test_space_particles_exits, whose
// particles_exit cases end the process; CTest runs each through tests/app/expect_exit.cmake. Each
// case writes its marker "<ID> ok" to stderr before its fatal call, and "returned" and exit 99
// after it. main refuses to run without SDL's dummy video driver, which keeps every fatal's box on
// stderr.
//
// [maintenance #389] space_unported and its test hook are gone with the last stub (TA-1.0.1.6 §4.8,
// §4.9; coding plan CP_389 D-2): the hook, its log or count and the checks that read it go. The
// paragraphs above that name the hook or a stub describe the file before #389.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "engine/draw/draw.h"
#include "engine/gui/gui.h"
#include "engine/mem/mem.h"
#include "engine/proc/proc.h"
#include "engine/tick/tick.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"
#include "game/space/space.h"
#include "game/world/world.h"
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

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
// Every compared value as one integer type, which utest prints on any compiler.
#define N(x) ((long long)(x))

enum { W = 320, H = 200, BLANK = 0xEE, DUST = 30, STREAKS = 20, DEBRIS = 12 };

// ---------------------------------------------------------------------------------- the start

static World tw;
static Sf3SceneState ts;
static SPACE_DUST td[DUST];
static BorlandRand rng;
static DRAWBUF *tgt;

#ifndef SPACE_PARTICLES_EXITS
// The globals' sentinels as begin left them (the exits build reads none).
static World world_before;
static Sf3SceneState sf3_before;
static uint32_t rand_before;
#endif

// [maintenance #389] The program image, a 320 x 200 target current and blank, g_view_rect, tw, ts,
// td and rng zero, g_world every byte 5Ah and g_rand's seed DEADBEEFh, the globals' sentinels.
static void begin(void)
{
    if (!host_init(true)) {
        exit(98);
    }
    tick_reset();
    draw_reset();
    mem_reset();
    world_reset();
    shared_reset();
    space_reset();
    util_reset();
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    tgt = drawbuf_create(W, H, 0, 50, 0, 0, &pos, &margin);
    if (tgt == NULL) {
        exit(98);
    }
    drawbuf_select(tgt);
    memset(tgt->bits, BLANK, (size_t)W * H);
    g_view_rect.x1 = 8;
    g_view_rect.y1 = 7;
    g_view_rect.x2 = 0xA7;
    g_view_rect.y2 = 0x8E;
    memset(&tw, 0, sizeof tw);
    memset(&ts, 0, sizeof ts);
    memset(td, 0, sizeof td);
    rng.seed = 0;
    memset(&g_world, 0x5A, sizeof g_world);
    g_rand.seed = 0xDEADBEEFu;
#ifndef SPACE_PARTICLES_EXITS
    memcpy(&world_before, &g_world, sizeof world_before);
    memcpy(&sf3_before, &g_sf3, sizeof sf3_before);
    rand_before = g_rand.seed;
#endif
}

#ifndef SPACE_PARTICLES_EXITS

// ------------------------------------------------------------------------- the checks

// What every rule function's case ends with (RF-1): the globals as begin left them, no stub.
static void end(int *utest_result)
{
    EXPECT_EQ(0, memcmp(&world_before, &g_world, sizeof world_before));
    EXPECT_EQ(0, memcmp(&sf3_before, &g_sf3, sizeof sf3_before));
    EXPECT_EQ(N(rand_before), N(g_rand.seed));
}

#define END() end(utest_result)

// Borland's generator: the next seed, the seed after n draws, and a draw's roll of k.
static uint32_t lcg(uint32_t s) { return s * 0x015A4E35u + 1u; }

static uint32_t seed_after(uint32_t s, int n)
{
    for (int i = 0; i < n; i++) {
        s = lcg(s);
    }
    return s;
}

static int32_t roll_next(uint32_t *s, int32_t k)
{
    *s = lcg(*s);
    return (int32_t)((*s >> 16) & 0x7FFFu) * k / 0x8000;
}

// A wanted roll: of k, within lo..hi.
typedef struct Want {
    int32_t k, lo, hi;
} Want;

#define IS(k, v) {(k), (v), (v)}
#define IN(k, lo, hi) {(k), (lo), (hi)}
#define ANY(k) {(k), 0, (k) - 1}

// The first seed from 1 up whose next n draws give want's rolls.
static uint32_t seed_for(const Want *want, size_t n)
{
    for (uint32_t seed = 1u; seed != 0u; seed++) {
        uint32_t s = seed;
        size_t i = 0;
        while (i < n) {
            int32_t r = roll_next(&s, want[i].k);
            if (r < want[i].lo || r > want[i].hi) {
                break;
            }
            i++;
        }
        if (i == n) {
            return seed;
        }
    }
    exit(97);
}

#define SEED_FOR(...)                                                                              \
    seed_for((const Want[]){__VA_ARGS__}, sizeof((const Want[]){__VA_ARGS__}) / sizeof(Want))

// rng at seed, and the check that it moved by n draws.
#define DRAWS_FROM(from, n) EXPECT_EQ(N(seed_after((from), (n))), N(rng.seed))

// The pixels that are not blank.
static int drawn(void)
{
    int c = 0;
    for (size_t i = 0; i < (size_t)W * H; i++) {
        c += tgt->bits[i] != BLANK ? 1 : 0;
    }
    return c;
}

static uint8_t px(int x, int y) { return tgt->bits[(size_t)y * W + (size_t)x]; }

// ------------------------------------------------------------- DU: space_dust_update

// td's 30 active and still (dx = dy = 0) at distinct places, but for the free ones from first.
static void dust_still(int first_free, int free_n)
{
    for (int i = 0; i < DUST; i++) {
        memset(&td[i], 0, sizeof td[i]);
        td[i].active = (i >= first_free && i < first_free + free_n) ? 0 : 1;
        td[i].x = (int16_t)(i - 15);
        td[i].y = (int16_t)(15 - i);
    }
}

// DU-1: the shift by the input: (1, 78) 79, (1, 79) 79, (2, 0) 1, (-1, -78) -79, (-1, -79) -79,
// (0, 1) 0, (0, -1) 0, (0, 0) 0; all particles active and still, speed 0: no draw.
UTEST(particles, DU_1_shift)
{
    static const struct {
        int16_t input, shift, want;
    } rows[8] = {{1, 78, 79},    {1, 79, 79}, {2, 0, 1},  {-1, -78, -79},
                 {-1, -79, -79}, {0, 1, 0},   {0, -1, 0}, {0, 0, 0}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        dust_still(0, 0);
        ts.dust_drift_input = rows[i].input;
        tw.dgroup.dust_shift = rows[i].shift;
        rng.seed = 77;
        space_dust_update(&tw, &ts, td, &rng);
        EXPECT_EQ(N(rows[i].want), N(tw.dgroup.dust_shift));
        DRAWS_FROM(77u, 0);
        END();
    }
}

// DU-2: dust_outward by (speed, view) from 0 and from 1: (1, 0) 1, (1, 200h) 0, (1, 1FFh) 1,
// (1, 201h) 1, (-1, 200h) 1, (-1, 0) 0, (0, 0) kept.
UTEST(particles, DU_2_outward)
{
    static const struct {
        int16_t speed, view, want;
    } rows[7] = {{1, 0, 1},      {1, 0x200, 0}, {1, 0x1FF, 1}, {1, 0x201, 1},
                 {-1, 0x200, 1}, {-1, 0, 0},    {0, 0, -1}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        for (int16_t from = 0; from <= 1; from++) {
            begin();
            dust_still(0, 0);
            tw.dgroup.ship_obj.speed = rows[i].speed;
            tw.dgroup.ship_obj.view = rows[i].view;
            ts.dust_outward = from;
            space_dust_update(&tw, &ts, td, &rng);
            EXPECT_EQ(N(rows[i].want < 0 ? from : rows[i].want), N(ts.dust_outward));
            END();
        }
    }
}

// DU-3: all free: last_speed 0, no draw and none starts; last_speed 1 with 30 chance rolls of 1 or
// more (the first exactly 1), 30 draws and none starts.
UTEST(particles, DU_3_no_start)
{
    begin();
    dust_still(0, DUST);
    tw.dgroup.last_speed = 0;
    rng.seed = 5;
    space_dust_update(&tw, &ts, td, &rng);
    DRAWS_FROM(5u, 0);
    for (int i = 0; i < DUST; i++) {
        EXPECT_EQ(N(0), N(td[i].active));
    }
    END();

    begin();
    dust_still(0, DUST);
    tw.dgroup.last_speed = 1;
    Want want[DUST];
    want[0] = (Want)IS(20, 1);
    for (int i = 1; i < DUST; i++) {
        want[i] = (Want)IN(20, 1, 19);
    }
    uint32_t seed = seed_for(want, DUST);
    rng.seed = seed;
    space_dust_update(&tw, &ts, td, &rng);
    DRAWS_FROM(seed, DUST);
    for (int i = 0; i < DUST; i++) {
        EXPECT_EQ(N(0), N(td[i].active));
    }
    END();
}

// DU-4: particle 0 starts looking ahead, inward (chance roll 0), the colour roll 0 / 9, the sign
// rolls 49 / 50; (dx, dy, shift) (1, 3, 70), (-1, 3, -70), (1, 2, 0), (1, -2, 0) (the shifts set
// at 71 and -71, which the step's decay takes to 70 and -70 before the dust): the walk stops at
// x + shift 80, -80, y 68, -68 and steps back to (9, 27), (-9, 27), (33, 66), (33, -66); colour
// 26h / 2Fh, +0Ah = +0Ch, active 7; 6 draws.
UTEST(particles, DU_4_start_inward)
{
    static const struct {
        int32_t color_roll, sx, mx, sy, my;
        int16_t shift, dx, dy, x, y;
        uint8_t color;
    } rows[4] = {
        {0, 49, 0, 49, 2, 71, 1, 3, 9, 27, 0x26},
        {9, 50, 0, 49, 2, -71, -1, 3, -9, 27, 0x2F},
        {0, 49, 0, 49, 1, 0, 1, 2, 33, 66, 0x26},
        {9, 49, 0, 50, 1, 0, 1, -2, 33, -66, 0x2F},
    };
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        dust_still(0, 1);
        td[0].unknown_0c = 0x1234;
        tw.dgroup.last_speed = 1;
        tw.dgroup.dust_shift = rows[i].shift;
        uint32_t seed = SEED_FOR(IS(20, 0), IS(10, rows[i].color_roll), IS(100, rows[i].sx),
                                 IS(3, rows[i].mx), IS(100, rows[i].sy), IS(3, rows[i].my));
        rng.seed = seed;
        space_dust_update(&tw, &ts, td, &rng);
        EXPECT_EQ(N(7), N(td[0].active));
        EXPECT_EQ(N(rows[i].color), N(td[0].color));
        EXPECT_EQ(N(0x1234), N(td[0].unknown_0a));
        EXPECT_EQ(N(rows[i].dx), N(td[0].dx));
        EXPECT_EQ(N(rows[i].dy), N(td[0].dy));
        EXPECT_EQ(N(rows[i].x), N(td[0].x));
        EXPECT_EQ(N(rows[i].y), N(td[0].y));
        DRAWS_FROM(seed, 6);
        END();
    }
}

// DU-5: dx = dy = 1, the reroll roll 5: dy and y rerolled to 3, the walk (22, 66); 6: dx and x to
// 3, the walk (78, 26); 9 draws.
UTEST(particles, DU_5_reroll)
{
    static const struct {
        int32_t reroll;
        int16_t dx, dy, x, y;
    } rows[2] = {{5, 1, 3, 22, 66}, {6, 3, 1, 78, 26}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        dust_still(0, 1);
        tw.dgroup.last_speed = 1;
        uint32_t seed = SEED_FOR(IS(20, 0), ANY(10), IN(100, 0, 49), IS(3, 0), IN(100, 0, 49),
                                 IS(3, 0), IS(10, rows[i].reroll), IN(100, 0, 49), IS(3, 2));
        rng.seed = seed;
        space_dust_update(&tw, &ts, td, &rng);
        EXPECT_EQ(N(rows[i].dx), N(td[0].dx));
        EXPECT_EQ(N(rows[i].dy), N(td[0].dy));
        EXPECT_EQ(N(rows[i].x), N(td[0].x));
        EXPECT_EQ(N(rows[i].y), N(td[0].y));
        DRAWS_FROM(seed, 9);
        END();
    }
}

// DU-6: outward (dx 2, dy -3), view 0 with push rolls 0 / 19: x 8, y -69; view 200h with 19 / 0:
// x 46, y -12; 8 draws.
UTEST(particles, DU_6_start_outward)
{
    static const struct {
        int16_t view;
        int32_t kx, ky;
        int16_t x, y;
    } rows[2] = {{0, 0, 19, 8, -69}, {0x200, 19, 0, 46, -12}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        dust_still(0, 1);
        tw.dgroup.last_speed = 1;
        tw.dgroup.ship_obj.view = rows[i].view;
        ts.dust_outward = 1;
        uint32_t seed = SEED_FOR(IS(20, 0), ANY(10), IN(100, 0, 49), IS(3, 1), IN(100, 50, 99),
                                 IS(3, 2), IS(20, rows[i].kx), IS(20, rows[i].ky));
        rng.seed = seed;
        space_dust_update(&tw, &ts, td, &rng);
        EXPECT_EQ(N(2), N(td[0].dx));
        EXPECT_EQ(N(-3), N(td[0].dy));
        EXPECT_EQ(N(rows[i].x), N(td[0].x));
        EXPECT_EQ(N(rows[i].y), N(td[0].y));
        DRAWS_FROM(seed, 8);
        END();
    }
}

// DU-7: a side view's start (dx -2): views 300h, 100h, 55h inward x -78, 78, 78, outward 78, -78,
// -78; the row roll 0 / 135: y -68 / 67; 7 draws.
UTEST(particles, DU_7_start_side)
{
    static const struct {
        int16_t view, outward;
        int32_t row;
        int16_t x, y;
    } rows[6] = {{0x300, 0, 0, -78, -68}, {0x100, 0, 135, 78, 67}, {0x55, 0, 0, 78, -68},
                 {0x300, 1, 135, 78, 67}, {0x100, 1, 0, -78, -68}, {0x55, 1, 135, -78, 67}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        dust_still(0, 1);
        tw.dgroup.last_speed = 1;
        tw.dgroup.ship_obj.view = rows[i].view;
        ts.dust_outward = rows[i].outward;
        uint32_t seed = SEED_FOR(IS(20, 0), ANY(10), IN(100, 50, 99), IS(3, 1), IN(100, 0, 49),
                                 IS(3, 0), IS(136, rows[i].row));
        rng.seed = seed;
        space_dust_update(&tw, &ts, td, &rng);
        EXPECT_EQ(N(-2), N(td[0].dx));
        EXPECT_EQ(N(1), N(td[0].dy));
        EXPECT_EQ(N(rows[i].x), N(td[0].x));
        EXPECT_EQ(N(rows[i].y), N(td[0].y));
        DRAWS_FROM(seed, 7);
        END();
    }
}

// DU-8: an active particle at (10, 20), dx -2, dy 3: views 0 and 200h inward (12, 17), outward
// (8, 23); 100h inward (8, 20), outward (12, 20); 300h inward (12, 20), outward (8, 20); x 7FFFh
// dx 1 outward: -8000h. No draw.
UTEST(particles, DU_8_move)
{
    static const struct {
        int16_t view, outward, x, y;
    } rows[8] = {{0, 0, 12, 17},    {0x200, 0, 12, 17}, {0, 1, 8, 23},      {0x200, 1, 8, 23},
                 {0x100, 0, 8, 20}, {0x100, 1, 12, 20}, {0x300, 0, 12, 20}, {0x300, 1, 8, 20}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        dust_still(0, 0);
        td[0].x = 10;
        td[0].y = 20;
        td[0].dx = -2;
        td[0].dy = 3;
        tw.dgroup.last_speed = 1;
        tw.dgroup.ship_obj.view = rows[i].view;
        ts.dust_outward = rows[i].outward;
        rng.seed = 9;
        space_dust_update(&tw, &ts, td, &rng);
        EXPECT_EQ(N(rows[i].x), N(td[0].x));
        EXPECT_EQ(N(rows[i].y), N(td[0].y));
        EXPECT_EQ(N(1), N(td[0].active));
        DRAWS_FROM(9u, 0);
        END();
    }
    begin();
    dust_still(0, 0);
    td[0].x = 0x7FFF;
    td[0].dx = 1;
    ts.dust_outward = 1;
    space_dust_update(&tw, &ts, td, &rng);
    EXPECT_EQ(N(-0x8000), N(td[0].x));
    END();
}

// DU-9: particles 0 and 29 active with distinct steps, looking ahead outward: both moved, 29's
// values asserted.
UTEST(particles, DU_9_last)
{
    begin();
    dust_still(0, 0);
    td[0].dx = 1;
    td[29].dx = -4;
    td[29].dy = 5;
    ts.dust_outward = 1;
    space_dust_update(&tw, &ts, td, &rng);
    EXPECT_EQ(N(-14), N(td[0].x));
    EXPECT_EQ(N(14 - 4), N(td[29].x));
    EXPECT_EQ(N(-14 + 5), N(td[29].y));
    END();
}

// ------------------------------------------------------------- DD: space_dust_draw

// g_world for the drawer: zero, the view and the shift; g_sf3's dust_outward; td and g_world's
// dust all free.
static void dd_set(int16_t view, int16_t shift, int16_t outward)
{
    memset(&g_world, 0, sizeof g_world);
    g_world.dgroup.ship_obj.view = view;
    g_world.dgroup.dust_shift = shift;
    g_sf3.dust_outward = outward;
    memset(td, 0, sizeof td);
}

// Particle i active at (x, y) in colour c, g_world's record i active too.
static void dd_put(int i, int16_t x, int16_t y, uint8_t c)
{
    td[i].active = 7;
    td[i].x = x;
    td[i].y = y;
    td[i].color = c;
    g_world.dgroup.space_dust[i].active = 7;
}

// DD-1: inward, looking ahead or back: x -19 / -20, 19 / 20 (y 0) freed / kept; y -16 / -17,
// 16 / 17 (x 0) freed / kept, both records; outward, or looking to starboard, (0, 0) kept and
// drawn.
UTEST(particles, DD_1_centre)
{
    static const struct {
        int16_t x, y;
        bool kept;
    } rows[8] = {{-19, 0, false}, {-20, 0, true}, {19, 0, false}, {20, 0, true},
                 {0, -16, false}, {0, -17, true}, {0, 16, false}, {0, 17, true}};
    static const int16_t views[2] = {0, 0x200};
    for (size_t v = 0; v < COUNT(views); v++) {
        for (size_t i = 0; i < COUNT(rows); i++) {
            begin();
            dd_set(views[v], 0, 0);
            dd_put(3, rows[i].x, rows[i].y, 0x30);
            space_dust_draw(td);
            EXPECT_EQ(N(rows[i].kept ? 7 : 0), N(td[3].active));
            EXPECT_EQ(N(rows[i].kept ? 7 : 0), N(g_world.dgroup.space_dust[3].active));
            EXPECT_EQ(rows[i].kept ? 1 : 0, drawn());
            if (rows[i].kept) {
                EXPECT_EQ(N(0x30), N(px(0x57 + rows[i].x, 0x4A - rows[i].y)));
            }
        }
    }
    static const struct {
        int16_t view, outward;
    } others[2] = {{0, 1}, {0x100, 0}};
    for (size_t i = 0; i < COUNT(others); i++) {
        begin();
        dd_set(others[i].view, 0, others[i].outward);
        dd_put(3, 0, 0, 0x31);
        space_dust_draw(td);
        EXPECT_EQ(N(7), N(td[3].active));
        EXPECT_EQ(1, drawn());
        EXPECT_EQ(N(0x31), N(px(0x57, 0x4A)));
    }
}

// DD-2: shift 5, outward: c -79 / -80 and 79 / 80 kept / freed; y -67 / -68 and 67 / 68 kept /
// freed; the local record and g_world's of the same index both cleared.
UTEST(particles, DD_2_edges)
{
    static const struct {
        int16_t x, y;
        bool kept;
    } rows[8] = {{-84, 0, true}, {-85, 0, false}, {74, 0, true}, {75, 0, false},
                 {0, -67, true}, {0, -68, false}, {0, 67, true}, {0, 68, false}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        dd_set(0, 5, 1);
        dd_put(12, rows[i].x, rows[i].y, 0x32);
        space_dust_draw(td);
        EXPECT_EQ(N(rows[i].kept ? 7 : 0), N(td[12].active));
        EXPECT_EQ(N(rows[i].kept ? 7 : 0), N(g_world.dgroup.space_dust[12].active));
        EXPECT_EQ(rows[i].kept ? 1 : 0, drawn());
        if (rows[i].kept) {
            EXPECT_EQ(N(0x32), N(px(0x57 + rows[i].x + 5, 0x4A - rows[i].y)));
        }
    }
}

// DD-3: particles 0 and 29 active at distinct places and colours, 1 inactive, shift 5: the two
// pixels, 29's included, none for 1.
UTEST(particles, DD_3_pixels)
{
    begin();
    dd_set(0x100, 5, 0);
    dd_put(0, 10, 20, 0x33);
    dd_put(29, -30, -40, 0x34);
    td[1].x = 1;
    td[1].y = 1;
    td[1].color = 0x35;
    space_dust_draw(td);
    EXPECT_EQ(2, drawn());
    EXPECT_EQ(N(0x33), N(px(0x57 + 10 + 5, 0x4A - 20)));
    EXPECT_EQ(N(0x34), N(px(0x57 - 30 + 5, 0x4A + 40)));
}

// ------------------------------------------------------------- JU: jam_streaks_update

// tw's 20 streaks active and still at distinct places, but for the free ones from first.
static void streaks_still(JAM_STREAK *st, int first_free, int free_n)
{
    for (int i = 0; i < STREAKS; i++) {
        memset(&st[i], 0, sizeof st[i]);
        st[i].active = (i >= first_free && i < first_free + free_n) ? 0 : 1;
        st[i].x = (int16_t)(i - 10);
        st[i].y = (int16_t)(10 - i);
    }
}

// JU-1: a free streak: the start roll 7, not started (1 draw); 6, started (5 draws) in directions
// 0-7 with the long roll 0 / 4 and the colour roll 0 / 15: CP_163 C-3's (dx, dy), x 3dx, y 3dy,
// len 0, colour 20h / 2Fh, active 7.
UTEST(particles, JU_1_start)
{
    begin();
    JAM_STREAK *st = tw.dgroup.jam_streaks;
    streaks_still(st, 0, 1);
    uint32_t seed = SEED_FOR(IS(10, 7));
    rng.seed = seed;
    jam_streaks_update(&tw, &rng);
    EXPECT_EQ(N(0), N(st[0].active));
    DRAWS_FROM(seed, 1);
    END();

    static const int16_t dirs[8][2] = {{1, 1},   {1, 1},   {1, -1}, {1, -1},
                                       {-1, -1}, {-1, -1}, {-1, 1}, {-1, 1}};
    for (int d = 0; d < 8; d++) {
        begin();
        st = tw.dgroup.jam_streaks;
        streaks_still(st, 0, 1);
        int32_t m = (d % 2 == 0) ? 0 : 4;
        int32_t c = (d % 2 == 0) ? 15 : 0;
        seed = SEED_FOR(IS(10, 6), IS(8, d), IS(5, m), ANY(1), IS(16, c));
        rng.seed = seed;
        jam_streaks_update(&tw, &rng);
        int16_t len_axis = (int16_t)(1 + m);
        // The long axis: y for 0, 3, 4, 7; x for 1, 2, 5, 6.
        bool long_y = d == 0 || d == 3 || d == 4 || d == 7;
        int16_t dx = (int16_t)(dirs[d][0] * (long_y ? 1 : len_axis));
        int16_t dy = (int16_t)(dirs[d][1] * (long_y ? len_axis : 1));
        EXPECT_EQ(N(dx), N(st[0].dx));
        EXPECT_EQ(N(dy), N(st[0].dy));
        EXPECT_EQ(N(3 * dx), N(st[0].x));
        EXPECT_EQ(N(3 * dy), N(st[0].y));
        EXPECT_EQ(N(0), N(st[0].len));
        EXPECT_EQ(N(0x20 + c), N(st[0].color));
        EXPECT_EQ(N(7), N(st[0].active));
        DRAWS_FROM(seed, 5);
        END();
    }
}

// JU-2: an active streak: frame_count 1 / 2, len + 1 / kept; x -80 / -79 moving -1, 80 / 79
// moving +1, freed / kept; y the same at -68 / -67 and 68 / 67; no draw.
UTEST(particles, JU_2_move)
{
    static const struct {
        uint32_t frame;
        int16_t x, y, dx, dy;
        bool kept;
        int16_t len;
    } rows[10] = {
        {1, 0, 0, 1, 1, true, 4},     {2, 0, 0, 1, 1, true, 3},    {2, -80, 0, -1, 0, false, 3},
        {2, -79, 0, -1, 0, true, 3},  {2, 80, 0, 1, 0, false, 3},  {2, 79, 0, 1, 0, true, 3},
        {2, 0, -68, 0, -1, false, 3}, {2, 0, -67, 0, -1, true, 3}, {2, 0, 68, 0, 1, false, 3},
        {2, 0, 67, 0, 1, true, 3},
    };
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        JAM_STREAK *st = tw.dgroup.jam_streaks;
        streaks_still(st, 0, 0);
        tw.dgroup.frame_count = rows[i].frame;
        st[5].x = rows[i].x;
        st[5].y = rows[i].y;
        st[5].dx = rows[i].dx;
        st[5].dy = rows[i].dy;
        st[5].len = 3;
        rng.seed = 11;
        jam_streaks_update(&tw, &rng);
        EXPECT_EQ(N(rows[i].len), N(st[5].len));
        EXPECT_EQ(N(rows[i].x + rows[i].dx), N(st[5].x));
        EXPECT_EQ(N(rows[i].y + rows[i].dy), N(st[5].y));
        EXPECT_EQ(N(rows[i].kept ? 1 : 0), N(st[5].active));
        DRAWS_FROM(11u, 0);
        END();
    }
}

// JU-3: streaks 0 and 19 active with distinct steps: 19 moved.
UTEST(particles, JU_3_last)
{
    begin();
    JAM_STREAK *st = tw.dgroup.jam_streaks;
    streaks_still(st, 0, 0);
    st[0].dx = 1;
    st[19].dx = 2;
    st[19].dy = -3;
    jam_streaks_update(&tw, &rng);
    EXPECT_EQ(N(-9), N(st[0].x));
    EXPECT_EQ(N(9 + 2), N(st[19].x));
    EXPECT_EQ(N(-9 - 3), N(st[19].y));
    END();
}

// ------------------------------------------------------------- JD: jam_streaks_draw

// g_world zero, its streak i active at (x, y) by (dx, dy), len, colour c.
static void jd_put(int i, int16_t x, int16_t y, int16_t dx, int16_t dy, int16_t len, int16_t c)
{
    JAM_STREAK *p = &g_world.dgroup.jam_streaks[i];
    p->active = 7;
    p->x = x;
    p->y = y;
    p->dx = dx;
    p->dy = dy;
    p->len = len;
    p->color = c;
}

// JD-1: (0, 0) by (2, 1), len 3, colour 21h: the line (88, 75)-(94, 72), 7 pixels; an inactive one
// draws nothing.
UTEST(particles, JD_1_line)
{
    begin();
    memset(&g_world, 0, sizeof g_world);
    jd_put(4, 0, 0, 2, 1, 3, 0x21);
    JAM_STREAK *off = &g_world.dgroup.jam_streaks[6];
    off->x = -20;
    off->y = -20;
    off->dx = 1;
    off->len = 5;
    off->color = 0x22;
    jam_streaks_draw();
    EXPECT_EQ(7, drawn());
    EXPECT_EQ(N(0x21), N(px(88, 75)));
    EXPECT_EQ(N(0x21), N(px(94, 72)));
    EXPECT_EQ(N(7), N(g_world.dgroup.jam_streaks[4].active));
}

// JD-2: crossing x = A7h (163 to 173 on row 75): columns 163-167 only; wholly right (x 100):
// active 0, no pixel.
UTEST(particles, JD_2_clip)
{
    begin();
    memset(&g_world, 0, sizeof g_world);
    jd_put(0, 75, 0, 1, 0, 10, 0x23);
    jam_streaks_draw();
    EXPECT_EQ(5, drawn());
    EXPECT_EQ(N(0x23), N(px(163, 75)));
    EXPECT_EQ(N(0x23), N(px(167, 75)));
    EXPECT_EQ(N(BLANK), N(px(168, 75)));
    EXPECT_EQ(N(7), N(g_world.dgroup.jam_streaks[0].active));

    begin();
    memset(&g_world, 0, sizeof g_world);
    jd_put(0, 100, 0, 1, 0, 2, 0x23);
    jam_streaks_draw();
    EXPECT_EQ(0, drawn());
    EXPECT_EQ(N(0), N(g_world.dgroup.jam_streaks[0].active));
}

// JD-3: streak 19 the only active: drawn.
UTEST(particles, JD_3_last)
{
    begin();
    memset(&g_world, 0, sizeof g_world);
    jd_put(19, -5, 6, 0, 0, 0, 0x24);
    jam_streaks_draw();
    EXPECT_EQ(1, drawn());
    EXPECT_EQ(N(0x24), N(px(0x58 - 5, 0x4B - 6)));
}

// ------------------------------------------------------------- SP: debris_spawn

// tw's debris 0 to n - 1 in view, debris_max max.
static void sp_set(uint8_t max, int n)
{
    tw.dgroup.debris_max = max;
    for (int i = 0; i < n; i++) {
        tw.dgroup.debris[i].view = 1;
        tw.dgroup.debris[i].size = (int16_t)(100 + i);
    }
}

// SP-1: the slot: max 4 with 0-1 in view, slot 2 (5 draws); all 4 in view, nothing and no draw;
// max 0, nothing; max 13 with 0-10 in view, slot 11; max 12 with all 12 in view, nothing.
UTEST(particles, SP_1_slot)
{
    static const struct {
        uint8_t max;
        int in_view, slot;
    } rows[5] = {{4, 2, 2}, {4, 4, -1}, {0, 0, -1}, {13, 11, 11}, {12, 12, -1}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        sp_set(rows[i].max, rows[i].in_view);
        rng.seed = 21;
        debris_spawn(&tw, 1000, &rng);
        for (int k = 0; k < DEBRIS; k++) {
            bool spawned = k == rows[i].slot;
            bool was = k < rows[i].in_view;
            EXPECT_EQ(N(spawned || was ? 1 : 0), N(tw.dgroup.debris[k].view));
            if (was) {
                EXPECT_EQ(N(100 + k), N(tw.dgroup.debris[k].size));
            }
            if (spawned) {
                EXPECT_EQ(N(1), N(tw.dgroup.debris[k].kind));
            }
        }
        DRAWS_FROM(21u, rows[i].slot < 0 ? 0 : 5);
        END();
    }
}

// SP-2: the slot prefilled 5Ah but its view 0, the ship's cells and sys distinct: zeroed but view
// 1, the cells and sys, alt 0, kind 1, the frame roll 0 / 9, the size roll 0 / 589 (600 / 1189),
// in a field (1, then 3) 0 / 499 (1105 / 1604).
UTEST(particles, SP_2_fields)
{
    static const struct {
        uint8_t field;
        int32_t size_k, size_roll, frame;
        int16_t size;
    } rows[4] = {
        {0, 590, 0, 9, 600}, {0, 590, 589, 0, 1189}, {1, 500, 0, 9, 1105}, {3, 500, 499, 0, 1604}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        SPACE_OBJECT *o = &tw.dgroup.debris[0];
        memset(o, 0x5A, sizeof *o);
        o->view = 0;
        tw.dgroup.debris_max = 4;
        tw.dgroup.in_asteroid_field = rows[i].field;
        SPACE_POS *ship = &tw.dgroup.ship_obj.pos;
        ship->cell_x = 11;
        ship->cell_y = 12;
        ship->sys_x = 13;
        ship->sys_y = 14;
        uint32_t seed = SEED_FOR(IS(rows[i].size_k, rows[i].size_roll), IS(10, rows[i].frame),
                                 ANY(100), ANY(40), ANY(20));
        rng.seed = seed;
        debris_spawn(&tw, 1000, &rng);
        EXPECT_EQ(N(1), N(o->view));
        EXPECT_EQ(N(11), N(o->pos.cell_x));
        EXPECT_EQ(N(12), N(o->pos.cell_y));
        EXPECT_EQ(N(13), N(o->pos.sys_x));
        EXPECT_EQ(N(14), N(o->pos.sys_y));
        EXPECT_EQ(N(0), N(o->alt));
        EXPECT_EQ(N(1), N(o->kind));
        EXPECT_EQ(N(0), N(o->active));
        EXPECT_EQ(N(0), N(o->unknown_20));
        EXPECT_EQ(N(0), N(o->spelljamming));
        EXPECT_EQ(N(rows[i].frame), N(o->frame));
        EXPECT_EQ(N(rows[i].size), N(o->size));
        DRAWS_FROM(seed, 5);
        END();
    }
}

// SP-3: the drift rolls 10, 11, 35, 36, 60, 61, 80, 81: unknown_24 0, -1, -1, 1, 1, -2, -2, 2.
UTEST(particles, SP_3_drift)
{
    static const int32_t rolls[8] = {10, 11, 35, 36, 60, 61, 80, 81};
    static const int16_t want[8] = {0, -1, -1, 1, 1, -2, -2, 2};
    for (size_t i = 0; i < COUNT(rolls); i++) {
        begin();
        tw.dgroup.debris_max = 1;
        uint32_t seed = SEED_FOR(ANY(590), ANY(10), IS(100, rolls[i]), ANY(40), ANY(20));
        rng.seed = seed;
        debris_spawn(&tw, 1000, &rng);
        EXPECT_EQ(N(want[i]), N(tw.dgroup.debris[0].unknown_24));
        DRAWS_FROM(seed, 5);
        END();
    }
}

// SP-4: the place, dist 3000 from the ship at (100, 200), the speed roll 0 (speed 8, the move 9):
// turn 0 at heading 0 with the heading roll 20 (the debris' heading 200h): x 100, y 200 + 3000 - 9
// (5 draws); turn 1 at heading C9h and turn -1 at heading 137h, the turn roll 0, both a direction
// of 100h: x 100 + 3000, y 200, then the move along 2B5h (sine -3670, cosine -1819: -9, -4) and
// 323h (sine -4002, cosine 873: -9, +1) (6 draws).
UTEST(particles, SP_4_place)
{
    begin();
    tw.dgroup.debris_max = 1;
    tw.dgroup.ship_obj.pos.x = 100;
    tw.dgroup.ship_obj.pos.y = 200;
    uint32_t seed = SEED_FOR(ANY(590), ANY(10), ANY(100), IS(40, 20), IS(20, 0));
    rng.seed = seed;
    debris_spawn(&tw, 3000, &rng);
    SPACE_OBJECT *o = &tw.dgroup.debris[0];
    EXPECT_EQ(N(0x200), N(o->heading));
    EXPECT_EQ(N(8), N(o->speed));
    EXPECT_EQ(N(100), N(o->pos.x));
    EXPECT_EQ(N(200 + 3000 - 9), N(o->pos.y));
    DRAWS_FROM(seed, 5);
    END();

    static const struct {
        int8_t turn;
        int16_t heading, debris_heading;
        int32_t mx, my;
    } rows[2] = {{1, 0xC9, 0x2B5, -9, -4}, {-1, 0x137, 0x323, -9, 1}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        tw.dgroup.debris_max = 1;
        tw.dgroup.ship_obj.pos.x = 100;
        tw.dgroup.ship_obj.pos.y = 200;
        tw.dgroup.ship_obj.heading = rows[i].heading;
        tw.dgroup.turn_input = rows[i].turn;
        seed = SEED_FOR(ANY(590), ANY(10), ANY(100), IS(45, 0), IS(40, 0), IS(20, 0));
        rng.seed = seed;
        debris_spawn(&tw, 3000, &rng);
        o = &tw.dgroup.debris[0];
        EXPECT_EQ(N(rows[i].debris_heading), N(o->heading));
        EXPECT_EQ(N(100 + 3000 + rows[i].mx), N(o->pos.x));
        EXPECT_EQ(N(200 + rows[i].my), N(o->pos.y));
        DRAWS_FROM(seed, 6);
        END();
    }
}

// SP-5: the ship's heading 3FFh with the heading roll 39: the debris' heading 612h (unmasked); the
// speed roll 0 / 19: speed 8 / 27.
UTEST(particles, SP_5_heading_speed)
{
    static const struct {
        int32_t speed_roll;
        int16_t speed;
    } rows[2] = {{0, 8}, {19, 27}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        tw.dgroup.debris_max = 1;
        tw.dgroup.ship_obj.heading = 0x3FF;
        uint32_t seed =
            SEED_FOR(ANY(590), ANY(10), ANY(100), IS(40, 39), IS(20, rows[i].speed_roll));
        rng.seed = seed;
        debris_spawn(&tw, 1000, &rng);
        EXPECT_EQ(N(0x612), N(tw.dgroup.debris[0].heading));
        EXPECT_EQ(N(rows[i].speed), N(tw.dgroup.debris[0].speed));
        DRAWS_FROM(seed, 5);
        END();
    }
}

// ------------------------------------------------------------- DF: debris_drift_update

// DF-1: debris 3 view 0 speed 9, not moved; view 1 speed 0, not moved; view 1 speed 9 heading 0,
// y + 10.
UTEST(particles, DF_1_move)
{
    static const struct {
        int16_t view, speed;
        int32_t y;
    } rows[3] = {{0, 9, 50}, {1, 0, 50}, {1, 9, 60}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        tw.dgroup.frame_count = 1;
        SPACE_OBJECT *o = &tw.dgroup.debris[3];
        o->view = rows[i].view;
        o->speed = rows[i].speed;
        o->pos.y = 50;
        debris_drift_update(&tw);
        EXPECT_EQ(N(rows[i].y), N(o->pos.y));
        EXPECT_EQ(N(0), N(o->pos.x));
        END();
    }
}

// A moving debris 5 (speed 1, heading 0) with drift u24 and alt, at frame f looking view; then
// the call.
static SPACE_OBJECT *df_run(int16_t u24, int16_t alt, uint32_t f, int16_t view)
{
    begin();
    tw.dgroup.frame_count = f;
    tw.dgroup.ship_obj.view = view;
    SPACE_OBJECT *o = &tw.dgroup.debris[5];
    o->view = 1;
    o->speed = 1;
    o->unknown_24 = u24;
    o->alt = alt;
    debris_drift_update(&tw);
    return o;
}

// DF-2: u24 2 looking ahead / back / to starboard at frame 44: alt + 2 / - 2 / kept, at 45 kept;
// u24 -2 at 44 looking ahead: - 2; u24 7FECh (the divisor FFFF8000h) at FFFF8000h changed and
// freed, at 8000h kept.
UTEST(particles, DF_2_period)
{
    static const struct {
        uint32_t frame;
        int16_t u24, view, alt, viewed;
    } rows[8] = {{44, 2, 0, 12, 1},
                 {44, 2, 0x200, 8, 1},
                 {44, 2, 0x100, 10, 1},
                 {45, 2, 0, 10, 1},
                 {45, 2, 0x200, 10, 1},
                 {44, -2, 0, 8, 1},
                 {0xFFFF8000u, 0x7FEC, 0, 10 + 0x7FEC, 0},
                 {0x8000u, 0x7FEC, 0, 10, 1}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        SPACE_OBJECT *o = df_run(rows[i].u24, 10, rows[i].frame, rows[i].view);
        EXPECT_EQ(N(rows[i].alt), N(o->alt));
        EXPECT_EQ(N(rows[i].viewed), N(o->view));
        EXPECT_EQ(N(2), N(o->pos.y));
        END();
    }
}

// DF-3: the limit at frame 0 looking ahead: alt 66 / 67 + 2 kept / freed; -66 / -67 - 2 kept /
// freed; -32768 with u24 0 kept.
UTEST(particles, DF_3_limit)
{
    static const struct {
        int16_t u24, alt, viewed;
    } rows[5] = {{2, 66, 1}, {2, 67, 0}, {-2, -66, 1}, {-2, -67, 0}, {0, -32768, 1}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        SPACE_OBJECT *o = df_run(rows[i].u24, rows[i].alt, 0, 0);
        EXPECT_EQ(N(rows[i].viewed), N(o->view));
        END();
    }
}

// DF-4: debris 0 and 11 moving with distinct drifts at frame 0 looking ahead: 11 moved and its
// alt changed.
UTEST(particles, DF_4_last)
{
    begin();
    for (int i = 0; i < DEBRIS; i += 11) {
        SPACE_OBJECT *o = &tw.dgroup.debris[i];
        o->view = 1;
        o->speed = (int16_t)(1 + i);
        o->unknown_24 = (int16_t)(1 + i / 11);
    }
    debris_drift_update(&tw);
    EXPECT_EQ(N(2), N(tw.dgroup.debris[0].pos.y));
    EXPECT_EQ(N(1), N(tw.dgroup.debris[0].alt));
    EXPECT_EQ(N(13), N(tw.dgroup.debris[11].pos.y));
    EXPECT_EQ(N(2), N(tw.dgroup.debris[11].alt));
    END();
}

// ------------------------------------------------------------- BO: debris_bounce_update

// tw's debris i in view, active, moving, at (x, 0), heading h.
static SPACE_OBJECT *bo_put(int i, int32_t x, int16_t h)
{
    SPACE_OBJECT *o = &tw.dgroup.debris[i];
    o->view = 1;
    o->active = 1;
    o->speed = 5;
    o->pos.x = x;
    o->heading = h;
    return o;
}

// BO-1: (0, 1) 39 apart with headings 3F0h and 10h and both rolls 0: 1Dh and 3E3h, 2 draws; 40
// apart: nothing, no draw.
UTEST(particles, BO_1_bounce)
{
    begin();
    tw.dgroup.debris_max = 2;
    SPACE_OBJECT *a = bo_put(0, 0, 0x3F0);
    SPACE_OBJECT *b = bo_put(1, 39, 0x10);
    uint32_t seed = SEED_FOR(IS(45, 0), IS(45, 0));
    rng.seed = seed;
    debris_bounce_update(&tw, &rng);
    EXPECT_EQ(N(0x1D), N(a->heading));
    EXPECT_EQ(N(0x3E3), N(b->heading));
    DRAWS_FROM(seed, 2);
    END();

    begin();
    tw.dgroup.debris_max = 2;
    a = bo_put(0, 0, 0x3F0);
    b = bo_put(1, 40, 0x10);
    rng.seed = 31;
    debris_bounce_update(&tw, &rng);
    EXPECT_EQ(N(0x3F0), N(a->heading));
    EXPECT_EQ(N(0x10), N(b->heading));
    DRAWS_FROM(31u, 0);
    END();
}

// One BO case at max 3: debris 0 at 0, 1 and 2 at 10 and 20 with headings 100h, 200h, 300h, then
// adjust changes them, then the call; the three headings returned.
typedef void (*BoAdjust)(SPACE_OBJECT *d);

static void bo_three(BoAdjust adjust, int16_t *h, uint32_t *seed_used)
{
    begin();
    tw.dgroup.debris_max = 3;
    bo_put(0, 0, 0x100);
    bo_put(1, 10, 0x200);
    bo_put(2, 20, 0x300);
    adjust(tw.dgroup.debris);
    uint32_t seed = SEED_FOR(IS(45, 1), IS(45, 2));
    rng.seed = seed;
    debris_bounce_update(&tw, &rng);
    for (int i = 0; i < 3; i++) {
        h[i] = tw.dgroup.debris[i].heading;
    }
    *seed_used = seed;
}

static void adj_i_inactive(SPACE_OBJECT *d)
{
    d[0].active = 0;
    d[1].view = 0;
    d[2].view = 0;
}

static void adj_i_out(SPACE_OBJECT *d)
{
    d[0].view = 0;
    d[1].view = 0;
    d[2].view = 0;
}

static void adj_j_skips(SPACE_OBJECT *d)
{
    d[1].view = 0;
    d[2].active = 0;
    d[0].active = 1;
}

static void adj_j_slow(SPACE_OBJECT *d)
{
    d[1].speed = 0;
    d[1].active = 0;
    d[2].active = 0;
}

static void adj_drift_7(SPACE_OBJECT *d)
{
    d[0].unknown_24 = 3;
    d[1].unknown_24 = -4;
    d[1].active = 0;
    d[2].view = 0;
}

static void adj_drift_8(SPACE_OBJECT *d)
{
    d[0].unknown_24 = 3;
    d[1].unknown_24 = -5;
    d[1].active = 0;
    d[2].view = 0;
}

static void adj_drift_8000(SPACE_OBJECT *d)
{
    d[0].unknown_24 = 0;
    d[1].unknown_24 = -32768;
    d[1].active = 0;
    d[2].view = 0;
}

// BO-2: i inactive (its partners out of view): none; i out of view: none; j = 1 out of view and
// j = 2 inactive but moving: (0, 2) turns (100h + 45 + 1, 300h - 45 - 2); j = 1 not moving:
// (0, 2); |drift difference| 7: (0, 1) turns, 8: none; 8000h (16-bit abs): turns.
UTEST(particles, BO_2_conditions)
{
    int16_t h[3];
    uint32_t seed = 0;
    bo_three(adj_i_inactive, h, &seed);
    EXPECT_EQ(N(0x100), N(h[0]));
    DRAWS_FROM(seed, 0);
    END();
    bo_three(adj_i_out, h, &seed);
    EXPECT_EQ(N(0x100), N(h[0]));
    DRAWS_FROM(seed, 0);
    END();
    bo_three(adj_j_skips, h, &seed);
    EXPECT_EQ(N(0x100 + 46), N(h[0]));
    EXPECT_EQ(N(0x200), N(h[1]));
    EXPECT_EQ(N(0x300 - 47), N(h[2]));
    DRAWS_FROM(seed, 2);
    END();
    bo_three(adj_j_slow, h, &seed);
    EXPECT_EQ(N(0x100 + 46), N(h[0]));
    EXPECT_EQ(N(0x200), N(h[1]));
    EXPECT_EQ(N(0x300 - 47), N(h[2]));
    END();
    bo_three(adj_drift_7, h, &seed);
    EXPECT_EQ(N(0x100 + 46), N(h[0]));
    EXPECT_EQ(N(0x200 - 47), N(h[1]));
    DRAWS_FROM(seed, 2);
    END();
    bo_three(adj_drift_8, h, &seed);
    EXPECT_EQ(N(0x100), N(h[0]));
    EXPECT_EQ(N(0x200), N(h[1]));
    DRAWS_FROM(seed, 0);
    END();
    bo_three(adj_drift_8000, h, &seed);
    EXPECT_EQ(N(0x100 + 46), N(h[0]));
    EXPECT_EQ(N(0x200 - 47), N(h[1]));
    END();
}

// BO-3: 0 near 1 and 2, 1 and 2 inactive: only (0, 1) turns, 2 keeps its heading.
UTEST(particles, BO_3_first_partner)
{
    begin();
    tw.dgroup.debris_max = 3;
    bo_put(0, 0, 0x100)->active = 1;
    bo_put(1, 10, 0x200)->active = 0;
    bo_put(2, 20, 0x300)->active = 0;
    uint32_t seed = SEED_FOR(IS(45, 1), IS(45, 2));
    rng.seed = seed;
    debris_bounce_update(&tw, &rng);
    EXPECT_EQ(N(0x100 + 46), N(tw.dgroup.debris[0].heading));
    EXPECT_EQ(N(0x200 - 47), N(tw.dgroup.debris[1].heading));
    EXPECT_EQ(N(0x300), N(tw.dgroup.debris[2].heading));
    DRAWS_FROM(seed, 2);
    END();
}

// BO-4: j in another cell at the same x, y: turns (cells not read); dx 65536, dy 0: turns (the
// squares wrap to 0).
UTEST(particles, BO_4_wrapped)
{
    static const struct {
        int32_t x, cell_x;
    } rows[2] = {{0, 7}, {65536, 0}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        tw.dgroup.debris_max = 2;
        bo_put(0, 0, 0x100);
        bo_put(1, rows[i].x, 0x200)->pos.cell_x = rows[i].cell_x;
        uint32_t seed = SEED_FOR(IS(45, 0), IS(45, 0));
        rng.seed = seed;
        debris_bounce_update(&tw, &rng);
        EXPECT_EQ(N(0x100 + 45), N(tw.dgroup.debris[0].heading));
        EXPECT_EQ(N(0x200 - 45), N(tw.dgroup.debris[1].heading));
        DRAWS_FROM(seed, 2);
        END();
    }
}

// BO-5: the pair (2, 3) at max 4 turns, at max 3 not; the pair (10, 11) at max 12 turns.
UTEST(particles, BO_5_max)
{
    static const struct {
        uint8_t max;
        int a;
        bool turns;
    } rows[3] = {{4, 2, true}, {3, 2, false}, {12, 10, true}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        tw.dgroup.debris_max = rows[i].max;
        bo_put(rows[i].a, 0, 0x100);
        bo_put(rows[i].a + 1, 5, 0x200);
        uint32_t seed = SEED_FOR(IS(45, 0), IS(45, 0));
        rng.seed = seed;
        debris_bounce_update(&tw, &rng);
        EXPECT_EQ(N(rows[i].turns ? 0x100 + 45 : 0x100), N(tw.dgroup.debris[rows[i].a].heading));
        EXPECT_EQ(N(rows[i].turns ? 0x200 - 45 : 0x200),
                  N(tw.dgroup.debris[rows[i].a + 1].heading));
        DRAWS_FROM(seed, rows[i].turns ? 2 : 0);
        END();
    }
}

// ------------------------------------------------------------- TX: speed_text

// TX-1: not spelljamming, speed 0, 7, -1, 7FFFh, 8000h into a buffer of 'Z': "0", "7", "-1",
// "32767", "-32768", buf returned, the bytes past the NUL still 'Z'.
UTEST(particles, TX_1_number)
{
    static const struct {
        int16_t speed;
        const char *text;
    } rows[5] = {{0, "0"}, {7, "7"}, {-1, "-1"}, {0x7FFF, "32767"}, {-0x8000, "-32768"}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        tw.dgroup.ship_obj.speed = rows[i].speed;
        char buf[16];
        memset(buf, 'Z', sizeof buf);
        char *r = speed_text(&tw, buf);
        EXPECT_TRUE(r == buf);
        EXPECT_STREQ(rows[i].text, buf);
        size_t n = strlen(rows[i].text);
        for (size_t k = n + 1; k < sizeof buf; k++) {
            EXPECT_EQ('Z', buf[k]);
        }
        END();
    }
}

// TX-2: spelljamming 1, -1, 5: "SPELLJAM" with its NUL, the rest 'Z'.
UTEST(particles, TX_2_spelljam)
{
    static const int16_t modes[3] = {1, -1, 5};
    for (size_t i = 0; i < COUNT(modes); i++) {
        begin();
        tw.dgroup.ship_obj.spelljamming = modes[i];
        tw.dgroup.ship_obj.speed = 3;
        char buf[16];
        memset(buf, 'Z', sizeof buf);
        EXPECT_TRUE(speed_text(&tw, buf) == buf);
        EXPECT_EQ(0, memcmp(buf, "SPELLJAM", 9));
        EXPECT_EQ('Z', buf[9]);
        END();
    }
}

#else

// ---------------------------------------------- suite particles_exit: one process for each case

// The marker proves the case ran to this point, whatever the exit code says.
static void mark(const char *id)
{
    fprintf(stderr, "%s ok\n", id);
    fflush(stderr);
}

// After a call that must have been fatal.
static void fatal_returned(void)
{
    fprintf(stderr, "returned\n");
    fflush(stderr);
    exit(99);
}

static void exit_begin(void)
{
    begin();
    shutdown_init();
}

// X-1: debris_max 13 with all 12 in view: the walk reaches index 12.
UTEST(particles_exit, X_1_spawn_walk_12)
{
    (void)utest_result;
    exit_begin();
    tw.dgroup.debris_max = 13;
    for (int i = 0; i < DEBRIS; i++) {
        tw.dgroup.debris[i].view = 1;
    }
    mark("X-1");
    debris_spawn(&tw, 1000, &rng);
    fatal_returned();
}

// X-2: debris_bounce_update at debris_max 13.
UTEST(particles_exit, X_2_bounce_max_13)
{
    (void)utest_result;
    exit_begin();
    tw.dgroup.debris_max = 13;
    mark("X-2");
    debris_bounce_update(&tw, &rng);
    fatal_returned();
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_space_particles: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
