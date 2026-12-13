// [DR-1.0.1 #157] [DR-1.0.1 #167] [DR-1.0.1 #225] space.nav (TA-1.0.1.6 §4.6, §4.7, §8, AD-2 (c),
// AD-6, AD-8; GD-1.0.1 RL-1, RL-4, RL-8; coding plan CP_157 §4): game/space's courses and
// navigation error, course_set_to_planet, course_set_to_poi and course_apply_nav_error (SJ_decomp
// src/sf3/OVL10.c, OVL11.c and SF3's disassembly; docs/game/sf3-navigation.md "Navigation",
// "Quirks"; CP_157 C-1 to C-5's readings written in as literals, the seeds' values from Borland's
// generator). No files, no time. T-6.1 adds the stage-5 cases.
//
// [DR-1.0.1 #167] The stage-5 cases (coding plan CP_167 §4, D-6): captain_has_sceptre (CS) and
// story_stage5_arrive (SA) from SJ_decomp src/sf3/OVL10.c and SF3's disassembly (CP_167 C-2 to
// C-4's readings as literals). CS and SA-1 run on a file start: begin, then SCRATCH/<leaf> the
// current game holding a DEFAULT.PIM written through world_item_write. SA-2-SA-4 run the real
// briefing_show(5) on a sandbox start (SJPORT_GAME_DIR's MISS5 files; skipped without it) in
// virtual time with an Enter at every 100-ms step until the call returns, on the same kind of
// current game. Every row checks the blocks it allocates freed, and the hook's log as stated; the
// hook records story_count at encounter_start. The exit X-5 is captain_has_sceptre's refused block.
//
// [DR-1.0.1 #225] encounter_start is ported (TA-1.0.1.8 §5, §10; coding plan CP_225 §4 EA-N): SA-1
// runs the real encounter on a sandbox start, its current game the sandbox's DEFAULT.CRW and .PTY
// with pim_default's items (no sceptre), CAPLOG.TMP fresh, the panel and the combat buttons of
// sysmenu_load, our ship's and the enemy's icon 0 and the frame strip crafted raw images. The
// anchor, the first present that finds the status box's layer with combat_state 0, records
// story_count and the seed and mutes the subscriber until the box is gone; the log's
// ": Encountered a " append is flagged even then.
//
// Every case starts from the program image (begin) ([maintenance #389] no hook). tw, tp and ts
// are a World, a PARTY and a scene state apart from g_world, g_party and g_sf3, and each row draws
// from a local stream; the globals hold sentinels (g_world every byte 5Ah, g_party's navigator at
// level 9, nav_planet 5 and nav_poi 9, g_rand's seed DEADBEEFh) that end asserts unchanged.
//
// Built a second time with SPACE_NAV_EXITS as test_space_nav_exits, whose nav_exit cases end the
// process; CTest runs each through tests/app/expect_exit.cmake. Each case writes its marker
// "<ID> ok" to stderr before its fatal call, and "returned" and exit 99 after it. main refuses to
// run without SDL's dummy video driver, which keeps every fatal's box on stderr.
//
// [maintenance #389] space_unported and its test hook are gone with the last stub (TA-1.0.1.6 §4.8,
// §4.9; coding plan CP_389 D-2): the hook, its log or count and the checks that read it go. The
// paragraphs above that name the hook or a stub describe the file before #389.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "engine/anim/anim.h"
#include "engine/content/content.h"
#include "engine/draw/draw.h"
#include "engine/draw/draw_test.h"
#include "engine/events/events.h"
#include "engine/files/files.h"
#include "engine/gui/gui.h"
#include "engine/input/input.h"
#include "engine/input/input_test.h"
#include "engine/mem/mem.h"
#include "engine/mem/mem_test.h"
#include "engine/proc/proc.h"
#include "engine/text/text.h"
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

// Every compared value as one integer type, which utest prints on any compiler.
#define N(x) ((long long)(x))

#ifndef SPACE_NAV_EXITS
// [DR-1.0.1 #167] The scratch folder of the stage-5 cases' current games (CP_167 D-6).
#ifndef SJPORT_TEST_SCRATCH
#error "SJPORT_TEST_SCRATCH names the test's scratch folder (tests/CMakeLists.txt)"
#endif
#define SCRATCH SJPORT_TEST_SCRATCH
#endif

// ---------------------------------------------------------------------------------- the start

enum { DEST = 90 };

static World tw;
static PARTY tp;
static Sf3SceneState ts;

#ifndef SPACE_NAV_EXITS
// The globals' sentinels as begin left them (the exits build reads none).
static World world_before;
static PARTY party_before;
static Sf3SceneState sf3_before;
static uint32_t seed_before;
#endif

// The program image, tw, tp and ts zero, the globals' sentinels. [maintenance #389]
static void begin(void)
{
    tick_reset();
    world_reset();
    shared_reset();
    space_reset();
    mem_reset();            // [DR-1.0.1 #167]
    mem_test_fail_alloc(0); // [DR-1.0.1 #167]
    memset(&tw, 0, sizeof tw);
    memset(&tp, 0, sizeof tp);
    memset(&ts, 0, sizeof ts);
    memset(&g_world, 0x5A, sizeof g_world);
    memset(&g_party, 0, sizeof g_party);
    g_party.crew_positions[4] = 1;
    g_party.position_level[4] = 9;
    g_sf3.nav_planet = 5;
    g_sf3.nav_poi = 9;
    g_rand.seed = 0xDEADBEEFu;
#ifndef SPACE_NAV_EXITS
    memcpy(&world_before, &g_world, sizeof world_before);
    memcpy(&party_before, &g_party, sizeof party_before);
    memcpy(&sf3_before, &g_sf3, sizeof sf3_before);
    seed_before = g_rand.seed;
#endif
}

#ifndef SPACE_NAV_EXITS

// What every case ends with: the globals as begin left them, no stub reached.
static void end(int *utest_result)
{
    EXPECT_EQ(0, memcmp(&world_before, &g_world, sizeof world_before));
    EXPECT_EQ(0, memcmp(&party_before, &g_party, sizeof party_before));
    EXPECT_EQ(0, memcmp(&sf3_before, &g_sf3, sizeof sf3_before));
    EXPECT_EQ(N(seed_before), N(g_rand.seed));
}

#define END() end(utest_result)

// ------------------------------------------------------------------------- the waypoints

// A waypoint as (x, y, cell_x, cell_y, sys_x, sys_y).
static SPACE_POS wp(int32_t x, int32_t y, int32_t cell_x, int32_t cell_y, int32_t sys_x,
                    int32_t sys_y)
{
    SPACE_POS p = {x, y, cell_x, cell_y, sys_x, sys_y};
    return p;
}

// The waypoint equals want; both on stderr if not.
static bool wp_is(const char *id, int i, const SPACE_POS *got, SPACE_POS want)
{
    bool ok = got->x == want.x && got->y == want.y && got->cell_x == want.cell_x &&
              got->cell_y == want.cell_y && got->sys_x == want.sys_x && got->sys_y == want.sys_y;
    if (!ok) {
        fprintf(stderr,
                "%s waypoint %d: (%ld, %ld, %ld, %ld, %ld, %ld), want (%ld, %ld, %ld, %ld, %ld, "
                "%ld)\n",
                id, i, (long)got->x, (long)got->y, (long)got->cell_x, (long)got->cell_y,
                (long)got->sys_x, (long)got->sys_y, (long)want.x, (long)want.y, (long)want.cell_x,
                (long)want.cell_y, (long)want.sys_x, (long)want.sys_y);
    }
    return ok;
}

// ------------------------------------------------------------------- NE: course_apply_nav_error

// The NE base: tw's ship at sys (0, 0), route[0] B0 and route[1] B1, one leg, destination "DEST";
// tp zero.
static SPACE_POS b0(void) { return wp(11, 12, 1300, -1400, 0, 0); }
static SPACE_POS b1(void) { return wp(21, 22, 2300, -2400, 90000, -600); }

static void ne_base(void)
{
    WorldDgroup *d = &tw.dgroup;
    memset(&d->ship_obj, 0, sizeof d->ship_obj);
    d->route[0] = b0();
    d->route[1] = b1();
    d->route_legs = 1;
    d->route_leg = 0;
    memset(d->destination_name, 0, sizeof d->destination_name);
    snprintf(d->destination_name, sizeof d->destination_name, "DEST");
    memset(&tp, 0, sizeof tp);
}

static PARTY tp_before;

// One NE row on the state set: the error drawn from seed; then the waypoints w0 and w1, the
// stream at after, the legs, the destination, the ship and tp as they were.
static void ne_row(int *utest_result, const char *id, uint32_t seed, SPACE_POS w0, SPACE_POS w1,
                   uint32_t after)
{
    BorlandRand rng = {seed};
    SPACE_OBJECT ship = tw.dgroup.ship_obj;
    memcpy(&tp_before, &tp, sizeof tp_before);
    course_apply_nav_error(&tw, &tp, &rng);
    EXPECT_EQ(N(after), N(rng.seed));
    EXPECT_TRUE(wp_is(id, 0, &tw.dgroup.route[0], w0));
    EXPECT_TRUE(wp_is(id, 1, &tw.dgroup.route[1], w1));
    EXPECT_EQ(N(1), N(tw.dgroup.route_legs));
    EXPECT_EQ(N(0), N(tw.dgroup.route_leg));
    EXPECT_STREQ("DEST", tw.dgroup.destination_name);
    EXPECT_EQ(0, memcmp(&ship, &tw.dgroup.ship_obj, sizeof ship));
    EXPECT_EQ(0, memcmp(&tp_before, &tp, sizeof tp_before));
}

#define NE_ROW(id, seed, w0, w1, after) ne_row(utest_result, (id), (seed), (w0), (w1), (after))

// NE-1: the roll's ends: (a) r 5 (d 0) is 50, the sys band then the narrow cells (9 draws); (a2) r
// 5 with d 30 the same; (b) r 6 with d 30 is 6 - 20 + 30 = 16, narrow; (c) r 94 is 74; (d) r 95
// is 0, nothing (1 draw).
UTEST(nav, NE_1_roll_ends)
{
    begin();
    ne_base();
    NE_ROW("NE-1 a", 5, wp(11, 12, 1040, -1905, -3, -1), wp(21, 22, 1771, -2749, 89998, -601),
           0x5BFA5182u);
    ne_base();
    tw.dgroup.route[0].sys_x = 30000;
    NE_ROW("NE-1 a2", 5, wp(11, 12, 1040, -1905, 29997, -1), wp(21, 22, 1771, -2749, 89998, -601),
           0x5BFA5182u);
    ne_base();
    tw.dgroup.route[0].sys_x = 30000;
    NE_ROW("NE-1 b", 6, wp(11, 12, 547, -2185, 30000, 0), wp(21, 22, 2262, -3148, 90000, -600),
           0xFBE597CBu);
    ne_base();
    NE_ROW("NE-1 c", 0x59, wp(11, 12, 2057, -1681, 1, 1), wp(21, 22, 2827, -1762, 90001, -601),
           0x8D017466u);
    ne_base();
    NE_ROW("NE-1 d", 0x5A, b0(), b1(), 0x79BF7EA3u);
    END();
}

// NE-2: the bands with d 0 and skill 0 (error r - 20): r 20 is 0, nothing; 21 and 40 narrow; 41
// and 60 wide; 61 the sys band and then, by the quirk, the narrow cells.
UTEST(nav, NE_2_bands)
{
    begin();
    ne_base();
    NE_ROW("NE-2 r20", 0x13, b0(), b1(), 0x19B3CDF0u);
    ne_base();
    NE_ROW("NE-2 r21", 0x14, wp(11, 12, 694, -1603, 0, 0), wp(21, 22, 2624, -2371, 90000, -600),
           0x3DB6DDD1u);
    ne_base();
    NE_ROW("NE-2 r40", 0x26, wp(11, 12, 884, -1541, 0, 0), wp(21, 22, 1718, -2057, 90000, -600),
           0x249F5C6Bu);
    ne_base();
    NE_ROW("NE-2 r41", 0x27, wp(11, 12, 285, -3078, 0, 0), wp(21, 22, 2052, -2834, 90000, -600),
           0xCDE52A90u);
    ne_base();
    NE_ROW("NE-2 r60", 0x39, wp(11, 12, 759, -2923, 0, 0), wp(21, 22, 3787, -2050, 90000, -600),
           0xB4CDA92Au);
    ne_base();
    NE_ROW("NE-2 r61", 0x3A, wp(11, 12, 1586, -1821, -1, 3), wp(21, 22, 1904, -2336, 89998, -601),
           0xBAE97CDBu);
    END();
}

// NE-3: the skill at r 61: (a) the navigator's level 2 before the captain's; (b) without a
// navigator the captain's 5 / 2 = 2: error 21, wide; (c) neither: skill 0, the sys band; (d) the
// captain's 255 / 2 = 127 and (e) the navigator's 200, levels unsigned: far below 0, nothing.
UTEST(nav, NE_3_skill)
{
    begin();
    static const struct {
        uint8_t pos4, lvl4, pos0, lvl0;
    } rows[5] = {{1, 2, 1, 9}, {0, 9, 1, 5}, {0, 9, 0, 9}, {0, 0, 1, 255}, {0x80, 200, 0, 0}};
    for (size_t i = 0; i < 2; i++) {
        ne_base();
        tp.crew_positions[4] = rows[i].pos4;
        tp.position_level[4] = rows[i].lvl4;
        tp.crew_positions[0] = rows[i].pos0;
        tp.position_level[0] = rows[i].lvl0;
        NE_ROW(i == 0 ? "NE-3 a" : "NE-3 b", 0x3A, wp(11, 12, 785, -248, 0, 0),
               wp(21, 22, 994, -3339, 90000, -600), 0x5E13774Fu);
    }
    ne_base();
    tp.crew_positions[4] = rows[2].pos4;
    tp.position_level[4] = rows[2].lvl4;
    tp.crew_positions[0] = rows[2].pos0;
    tp.position_level[0] = rows[2].lvl0;
    NE_ROW("NE-3 c", 0x3A, wp(11, 12, 1586, -1821, -1, 3), wp(21, 22, 1904, -2336, 89998, -601),
           0xBAE97CDBu);
    for (size_t i = 3; i < 5; i++) {
        ne_base();
        tp.crew_positions[4] = rows[i].pos4;
        tp.position_level[4] = rows[i].lvl4;
        tp.crew_positions[0] = rows[i].pos0;
        tp.position_level[0] = rows[i].lvl0;
        NE_ROW(i == 3 ? "NE-3 d" : "NE-3 e", 0x3A, b0(), b1(), 0x4E75B803u);
    }
    END();
}

// NE-4: d at r 20 (error d): (a) 999 from route[0] is d 0, nothing; 1000 is 1, narrow; (b) 21000
// on y is 21, wide; (c) (50000, 50000): the sum wraps to 705032704, isqrt_long 26552, d 26, wide
// (an unwrapped d 70 would take the sys band); (d) the ship at 5000 is d 5, narrow; route[1] is
// never d's operand (90000 away).
UTEST(nav, NE_4_distance)
{
    begin();
    ne_base();
    tw.dgroup.route[0].sys_x = 999;
    NE_ROW("NE-4 a 999", 0x13, wp(11, 12, 1300, -1400, 999, 0), b1(), 0x19B3CDF0u);
    ne_base();
    tw.dgroup.route[0].sys_x = 1000;
    NE_ROW("NE-4 a 1000", 0x13, wp(11, 12, 684, -1074, 1000, 0),
           wp(21, 22, 2141, -1855, 90000, -600), 0x94710FACu);
    ne_base();
    tw.dgroup.route[0].sys_y = -21000;
    NE_ROW("NE-4 b", 0x13, wp(11, 12, -241, -585, 0, -21000), wp(21, 22, 1902, -1038, 90000, -600),
           0x94710FACu);
    ne_base();
    tw.dgroup.route[0].sys_x = 50000;
    tw.dgroup.route[0].sys_y = 50000;
    NE_ROW("NE-4 c", 0x13, wp(11, 12, -241, -585, 50000, 50000),
           wp(21, 22, 1902, -1038, 90000, -600), 0x94710FACu);
    ne_base();
    tw.dgroup.ship_obj.pos.sys_x = 5000;
    NE_ROW("NE-4 d", 0x13, wp(11, 12, 684, -1074, 0, 0), wp(21, 22, 2141, -1855, 90000, -600),
           0x94710FACu);
    END();
}

// NE-5: the adds are 32-bit with carry and borrow, wrapping: (a) r 94: cell_x 65535 + 757 carries,
// 7FFFFF9Bh + 638 and 7FFFFFFFh + 1 wrap; (b) r 5: 65536 - 260 and 65636 - 505 borrow, 80000064h
// - 529 and 80000000h - 2 wrap.
UTEST(nav, NE_5_wraps)
{
    begin();
    ne_base();
    tw.dgroup.route[0].cell_x = 65535;
    tw.dgroup.route[1].cell_y = 0x7FFFFF9B;
    tw.dgroup.route[1].sys_x = 0x7FFFFFFF;
    NE_ROW("NE-5 a", 0x59, wp(11, 12, 66292, -1681, 1, 1),
           wp(21, 22, 2827, -2147483111, -0x7FFFFFFF - 1, -601), 0x8D017466u);
    ne_base();
    tw.dgroup.route[0].cell_x = 65536;
    tw.dgroup.route[0].cell_y = 65636;
    tw.dgroup.route[1].cell_x = -0x7FFFFFFF - 1 + 100;
    tw.dgroup.route[1].sys_x = -0x7FFFFFFF - 1;
    NE_ROW("NE-5 b", 5, wp(11, 12, 65276, 65131, -3, -1),
           wp(21, 22, 2147483219, -2749, 2147483646, -601), 0x5BFA5182u);
    END();
}

// ------------------------------------------------------------------------- the setters' state

// tw's 8 planets at (100 + i, 200 + i, 300 + i, -(400 + i), 0, 0) named "PLANETi", its 15 points
// at (500 + i, 600 + i, 700 + i, -(800 + i), 0, 0) named "POINTi"; the ship at sys (0, 0); the
// course base (B0, B1) with legs and leg as given and the destination 89 'Q' then a NUL; tp and ts
// zero.
static void set_base(uint8_t legs, uint8_t leg)
{
    WorldDgroup *d = &tw.dgroup;
    for (int i = 0; i < 8; i++) {
        PLANET *p = &d->planets[i];
        memset(p, 0, sizeof *p);
        p->pos = wp(100 + i, 200 + i, 300 + i, -(400 + i), 0, 0);
        snprintf(p->name, sizeof p->name, "PLANET%d", i);
    }
    for (int i = 0; i < 15; i++) {
        MAP_POI *p = &tw.game.pois[i];
        memset(p, 0, sizeof *p);
        p->pos = wp(500 + i, 600 + i, 700 + i, -(800 + i), 0, 0);
        snprintf(p->name, sizeof p->name, "POINT%d", i);
    }
    memset(&d->ship_obj, 0, sizeof d->ship_obj);
    d->route[0] = b0();
    d->route[1] = b1();
    d->route_legs = legs;
    d->route_leg = leg;
    memset(d->destination_name, 'Q', DEST - 1);
    d->destination_name[DEST - 1] = '\0';
    memset(&tp, 0, sizeof tp);
    memset(&ts, 0, sizeof ts);
}

// The destination: text and its NUL, then 'Q' up to byte 88 and a NUL at 89.
static bool dest_is(const char *text)
{
    const char *got = tw.dgroup.destination_name;
    size_t n = strlen(text);
    bool ok = memcmp(got, text, n + 1) == 0;
    for (size_t i = n + 1; ok && i < DEST - 1; i++) {
        ok = got[i] == 'Q';
    }
    ok = ok && got[DEST - 1] == '\0';
    if (!ok) {
        fprintf(stderr, "destination \"%.*s\", want \"%s\" then 'Q'\n", DEST, got, text);
    }
    return ok;
}

// A setter's run: planet or point by to_planet, from seed; then the stream at after and tp
// unchanged.
static void set_run(int *utest_result, bool to_planet, uint32_t seed, uint32_t after)
{
    BorlandRand rng = {seed};
    memcpy(&tp_before, &tp, sizeof tp_before);
    Sf3SceneState s = ts;
    if (to_planet) {
        course_set_to_planet(&tw, &tp, &ts, &rng);
    } else {
        course_set_to_poi(&tw, &tp, &ts, &rng);
    }
    EXPECT_EQ(N(after), N(rng.seed));
    EXPECT_EQ(0, memcmp(&tp_before, &tp, sizeof tp_before));
    EXPECT_EQ(0, memcmp(&s, &ts, sizeof s));
}

#define SET_RUN(to_planet, seed, after) set_run(utest_result, (to_planet), (seed), (after))

// ------------------------------------------------------------------- CP: course_set_to_planet

// CP-1: the selection -1: route_legs 0 and "None" (the 'Q' after its NUL kept), route_leg and the
// waypoints as they were, no draw.
UTEST(nav, CP_1_none)
{
    begin();
    set_base(1, 7);
    ts.nav_planet = -1;
    SET_RUN(true, 0x13, 0x13);
    EXPECT_EQ(N(0), N(tw.dgroup.route_legs));
    EXPECT_EQ(N(7), N(tw.dgroup.route_leg));
    EXPECT_TRUE(dest_is("None"));
    EXPECT_TRUE(wp_is("CP-1", 0, &tw.dgroup.route[0], b0()));
    EXPECT_TRUE(wp_is("CP-1", 1, &tw.dgroup.route[1], b1()));
    END();
}

// CP-2: planet 0 at r 95 (no error): one leg from 0, its name, both waypoints its six fields.
UTEST(nav, CP_2_planet_0)
{
    begin();
    set_base(0, 9);
    ts.nav_planet = 0;
    SET_RUN(true, 0x5A, 0x79BF7EA3u);
    EXPECT_EQ(N(1), N(tw.dgroup.route_legs));
    EXPECT_EQ(N(0), N(tw.dgroup.route_leg));
    EXPECT_TRUE(dest_is("PLANET0"));
    EXPECT_TRUE(wp_is("CP-2", 0, &tw.dgroup.route[0], wp(100, 200, 300, -400, 0, 0)));
    EXPECT_TRUE(wp_is("CP-2", 1, &tw.dgroup.route[1], wp(100, 200, 300, -400, 0, 0)));
    END();
}

// CP-3: planet 7 at sys (3000, -4000) (d 5) at r 5: error 50 on the copied course.
UTEST(nav, CP_3_planet_7)
{
    begin();
    set_base(0, 9);
    tw.dgroup.planets[7].pos.sys_x = 3000;
    tw.dgroup.planets[7].pos.sys_y = -4000;
    ts.nav_planet = 7;
    SET_RUN(true, 5, 0x5BFA5182u);
    EXPECT_EQ(N(1), N(tw.dgroup.route_legs));
    EXPECT_TRUE(dest_is("PLANET7"));
    EXPECT_TRUE(wp_is("CP-3", 0, &tw.dgroup.route[0], wp(107, 207, 47, -912, 2997, -4001)));
    EXPECT_TRUE(wp_is("CP-3", 1, &tw.dgroup.route[1], wp(107, 207, -222, -756, 2998, -4001)));
    END();
}

// CP-4: planet 3 with tp's navigator at level 1, r 41: error 11, narrow (g_party's level 9 would
// leave the course as copied): the setter passes its party on.
UTEST(nav, CP_4_party_passed)
{
    begin();
    set_base(0, 9);
    tp.crew_positions[4] = 1;
    tp.position_level[4] = 1;
    ts.nav_planet = 3;
    SET_RUN(true, 0x27, 0xCDE52A90u);
    EXPECT_TRUE(dest_is("PLANET3"));
    EXPECT_TRUE(wp_is("CP-4", 0, &tw.dgroup.route[0], wp(103, 203, -103, -1074, 0, 0)));
    EXPECT_TRUE(wp_is("CP-4", 1, &tw.dgroup.route[1], wp(103, 203, 204, -576, 0, 0)));
    END();
}

// CP-5: planet 2's name of 20 'N' without a NUL (planet 3's pos.x, 103, after it) is copied whole
// and NUL-ended; 19 'N' too.
UTEST(nav, CP_5_long_name)
{
    begin();
    static const size_t lens[2] = {20, 19};
    for (size_t i = 0; i < 2; i++) {
        set_base(0, 9);
        PLANET *p = &tw.dgroup.planets[2];
        memset(p->name, 0, sizeof p->name);
        memset(p->name, 'N', lens[i]);
        ASSERT_EQ(N(103), N(tw.dgroup.planets[3].pos.x));
        ts.nav_planet = 2;
        SET_RUN(true, 0x13, 0x19B3CDF0u);
        char want[24];
        memset(want, 0, sizeof want);
        memset(want, 'N', lens[i]);
        EXPECT_TRUE(dest_is(want));
    }
    END();
}

// ---------------------------------------------------------------------- CI: course_set_to_poi

// CI-1: the selection -1, as CP-1.
UTEST(nav, CI_1_none)
{
    begin();
    set_base(1, 7);
    ts.nav_poi = -1;
    SET_RUN(false, 0x13, 0x13);
    EXPECT_EQ(N(0), N(tw.dgroup.route_legs));
    EXPECT_EQ(N(7), N(tw.dgroup.route_leg));
    EXPECT_TRUE(dest_is("None"));
    EXPECT_TRUE(wp_is("CI-1", 0, &tw.dgroup.route[0], b0()));
    EXPECT_TRUE(wp_is("CI-1", 1, &tw.dgroup.route[1], b1()));
    END();
}

// CI-2: point 0 at r 20 (no error): one leg from 0, its name, both waypoints its six fields.
UTEST(nav, CI_2_point_0)
{
    begin();
    set_base(0, 9);
    ts.nav_poi = 0;
    SET_RUN(false, 0x13, 0x19B3CDF0u);
    EXPECT_EQ(N(1), N(tw.dgroup.route_legs));
    EXPECT_EQ(N(0), N(tw.dgroup.route_leg));
    EXPECT_TRUE(dest_is("POINT0"));
    EXPECT_TRUE(wp_is("CI-2", 0, &tw.dgroup.route[0], wp(500, 600, 700, -800, 0, 0)));
    EXPECT_TRUE(wp_is("CI-2", 1, &tw.dgroup.route[1], wp(500, 600, 700, -800, 0, 0)));
    END();
}

// CI-3: point 14 at sys (-3000, 4000) (d 5) at r 61: error 46, the sys band then narrow.
UTEST(nav, CI_3_point_14)
{
    begin();
    set_base(0, 9);
    tw.game.pois[14].pos.sys_x = -3000;
    tw.game.pois[14].pos.sys_y = 4000;
    ts.nav_poi = 14;
    SET_RUN(false, 0x3A, 0xBAE97CDBu);
    EXPECT_EQ(N(1), N(tw.dgroup.route_legs));
    EXPECT_TRUE(dest_is("POINT14"));
    EXPECT_TRUE(wp_is("CI-3", 0, &tw.dgroup.route[0], wp(514, 614, 1000, -1235, -3001, 4003)));
    EXPECT_TRUE(wp_is("CI-3", 1, &tw.dgroup.route[1], wp(514, 614, 318, -750, -3002, 3999)));
    END();
}

// CI-4: point 6 all zero with an empty name (not found) still gives the course, at r 21 narrow.
UTEST(nav, CI_4_point_unfound)
{
    begin();
    set_base(0, 9);
    memset(&tw.game.pois[6], 0, sizeof tw.game.pois[6]);
    ts.nav_poi = 6;
    SET_RUN(false, 0x14, 0x3DB6DDD1u);
    EXPECT_EQ(N(1), N(tw.dgroup.route_legs));
    EXPECT_TRUE(dest_is(""));
    EXPECT_TRUE(wp_is("CI-4", 0, &tw.dgroup.route[0], wp(0, 0, -606, -203, 0, 0)));
    EXPECT_TRUE(wp_is("CI-4", 1, &tw.dgroup.route[1], wp(0, 0, 324, 29, 0, 0)));
    END();
}

// CI-5: point 9's name of 20 'P' without a NUL (point 10's pos.x, 510, after it) is copied whole
// and NUL-ended; 19 'P' too.
UTEST(nav, CI_5_long_name)
{
    begin();
    static const size_t lens[2] = {20, 19};
    for (size_t i = 0; i < 2; i++) {
        set_base(0, 9);
        MAP_POI *p = &tw.game.pois[9];
        memset(p->name, 0, sizeof p->name);
        memset(p->name, 'P', lens[i]);
        ASSERT_EQ(N(510), N(tw.game.pois[10].pos.x));
        ts.nav_poi = 9;
        SET_RUN(false, 0x13, 0x19B3CDF0u);
        char want[24];
        memset(want, 0, sizeof want);
        memset(want, 'P', lens[i]);
        EXPECT_TRUE(dest_is(want));
    }
    END();
}

// ------------------------------------------------- CS, SA: captain_has_sceptre, story stage 5

// [DR-1.0.1 #167] The stage-5 cases (CP_167 §4, D-6).
enum { OFFICERS = 10, ITEMS = 16, PATH_LEN = 1024, STEP_NS = 100000000, KEY_ENTER = 0x1C };

static char cur[PATH_LEN];
static int16_t pim_ids[OFFICERS][ITEMS];

// The default items: item k of officer o has id 200 + 16o + k (no sceptre).
static void pim_default(void)
{
    for (int o = 0; o < OFFICERS; o++) {
        for (int k = 0; k < ITEMS; k++) {
            pim_ids[o][k] = (int16_t)(200 + 16 * o + k);
        }
    }
}

// SCRATCH/<leaf> the current game, its DEFAULT.PIM pim_ids' items through world_item_write.
static void current_game(const char *leaf)
{
    static uint8_t pim[OFFICERS * ITEMS * ITEM_SIZE];
    snprintf(cur, sizeof cur, "%s/%s", SCRATCH, leaf);
    for (int o = 0; o < OFFICERS; o++) {
        for (int k = 0; k < ITEMS; k++) {
            ITEM it;
            memset(&it, 0, sizeof it);
            it.id = pim_ids[o][k];
            world_item_write(&it, pim + ((size_t)o * ITEMS + (size_t)k) * ITEM_SIZE);
        }
    }
    char path[PATH_LEN + 16];
    snprintf(path, sizeof path, "%s/DEFAULT.PIM", cur);
    if (!host_remove_tree(cur) || !host_make_dirs(cur) || !host_save_file(path, pim, sizeof pim)) {
        exit(98);
    }
    FilesPlaces places = {NULL, cur};
    files_set_places(&places);
}

// The file start: begin, the files at their image, the current game of pim_ids.
static void file_begin(const char *leaf)
{
    if (!host_init(true)) {
        exit(98);
    }
    begin();
    files_reset();
    current_game(leaf);
}

// One CS row: the result, the globals as begin left them, no block left, no stub.
static void cs_row(int *utest_result, const char *leaf, int16_t want)
{
    file_begin(leaf);
    size_t live = mem_test_live();
    EXPECT_EQ(N(want), N(captain_has_sceptre()));
    EXPECT_EQ(N(live), N(mem_test_live()));
    end(utest_result);
}

#define CS_ROW(leaf, want) cs_row(utest_result, (leaf), (want))

// CS-1: only record 0 is read: officer 1's item 0 the sceptre, officer 0 none.
UTEST(nav, CS_1_captain_only)
{
    pim_default();
    pim_ids[1][0] = 125;
    CS_ROW("cs1", 0);
}

// CS-2: the 16th item, then the first: exactly 7.
UTEST(nav, CS_2_found)
{
    pim_default();
    pim_ids[0][15] = 125;
    CS_ROW("cs2a", 7);
    pim_default();
    pim_ids[0][0] = 125;
    CS_ROW("cs2b", 7);
}

// CS-3: a 16-bit compare: 124, 126, 017Dh and FF7Dh are not the sceptre.
UTEST(nav, CS_3_near_ids)
{
    pim_default();
    pim_ids[0][0] = 124;
    pim_ids[0][1] = 126;
    pim_ids[0][2] = 0x17D;
    pim_ids[0][3] = (int16_t)-131; // FF7Dh
    CS_ROW("cs3", 0);
}

// [DR-1.0.1 #225] SA-1 is a sandbox case below (CP_225 EA-N).

// ------------------------------------------------------------------------- the sandbox start

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

static FONT *f_one;

// The identity font (gui.controls) for every font: a glyph's rows are its character's code.
static FONT *font_make(uint8_t height, uint8_t advance)
{
    size_t size = 98 + (size_t)96 * height;
    uint8_t *b = calloc(size, 1);
    if (b == NULL) {
        exit(98);
    }
    b[0] = height;
    b[1] = 1;
    for (int i = 0; i < 96; i++) {
        b[2 + i] = (uint8_t)(advance - 1);
        for (int r = 0; r < height; r++) {
            b[98 + (size_t)i * height + (size_t)r] =
                (uint8_t)(r < height / 2 ? 0x20 + i : (0x20 + i) << 4);
        }
    }
    return (FONT *)b;
}

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

#define SANDBOX_CASE()                                                                             \
    do {                                                                                           \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP("SJPORT_GAME_DIR is not set: the case needs the sandbox's files");          \
        }                                                                                          \
    } while (0)

// What the run saw: the keys' schedule, the first briefing line's reads.
static bool pressing;
static uint64_t next_press;
static bool line_seen;
static int16_t stage_at_line, arg_at_line;
static MAP_POI slot0_at_line;

// [DR-1.0.1 #225] The encounter's anchor (below).
static void enc_anchor(void);
static bool enc_muted(const DomainEvent *ev);

// The time observer: an Enter's make and break at every 100-ms step while pressing.
// [DR-1.0.1 #225] The encounter's anchor first (CP_225 EA-N).
static void time_seen(uint64_t now, void *ctx)
{
    (void)ctx;
    enc_anchor();
    if (!pressing || now < next_press) {
        return;
    }
    HostInput make = {HOST_KEY, KEY_ENTER, false, true, 0, 0, 0, 0};
    HostInput brk = {HOST_KEY, KEY_ENTER, false, false, 0, 0, 0, 0};
    (void)host_push_input(&make);
    (void)host_push_input(&brk);
    next_press = now + STEP_NS;
}

// The subscriber: at the first printed line, the stage, story_arg and slot 0.
static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    if (enc_muted(ev)) { // [DR-1.0.1 #225]
        return;
    }
    if (ev->kind == EV_TEXT_LINE && !line_seen) {
        line_seen = true;
        stage_at_line = g_world.dgroup.story_stage;
        arg_at_line = g_world.dgroup.story_arg;
        slot0_at_line = g_world.game.pois[0];
    }
}

static uint8_t pal_saved[768], dac_saved[768];

// The sandbox start (CP_167 D-6): every module at its image in virtual time with the observer,
// lib_init(3)'s engine on SJPORT_GAME_DIR, the identity font, a 320 x 200 target with update
// records, a pattern palette in the DAC, the subscriber, and the current game of pim_ids with the
// sceptre as the captain's item 3. [maintenance #389]
static bool sandbox_begin(const char *leaf)
{
    if (!host_init(true)) {
        return false;
    }
    host_use_virtual_time(&clock_1993, time_seen, NULL);
    HostInput in;
    while (host_next_input(&in)) {
    }
    input_reset();
    input_test_bios_init(0);
    input_test_observe(NULL, NULL);
    tick_reset();
    tick_set_pause_box(gui_pause_box);
    draw_reset();
    draw_test_fail_alloc(0);
    files_reset();
    files_set_places(NULL);
    mem_reset();
    mem_test_fail_alloc(0);
    shutdown_init();
    text_reset();
    anim_reset();
    gui_reset();
    world_reset();
    shared_reset();
    space_reset();
    util_reset();
    if (!content_set_installation(game_dir())) {
        return false;
    }
    lib_init(3);
    shutdown_init();
    if (f_one == NULL) {
        f_one = font_make(6, 4);
    }
    g_font = f_one;
    g_font_tiny = f_one;
    g_font_normal = f_one;
    g_font_large = f_one;
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    if (drawbuf_create(320, 200, 0, 0x39, 0x400, 10, &pos, &margin) == NULL) {
        return false;
    }
    g_view_rect = (RECT){8, 7, 167, 142};
    for (int i = 0; i < 768; i++) {
        g_palette[i] = (uint8_t)((i * 37 + 11) & 0x3F);
    }
    video_set_palette(g_palette);
    memcpy(pal_saved, g_palette, sizeof pal_saved);
    memcpy(dac_saved, host_dac(), sizeof dac_saved);
    events_subscribe(on_event, NULL);
    pressing = false;
    next_press = 0;
    line_seen = false;
    pim_default();
    pim_ids[0][3] = 125;
    current_game(leaf);
    return true;
}

// [DR-1.0.1 #225] The encounter fixture (CP_225 §4 EA-N): the anchor's reads, the crafted icons
// (2 x 2 in 5Ch and 5Dh) and frame strip (2 x 1 to 6 x 1 in 27h-2Bh), raw.
typedef struct EncSeen {
    bool armed, seen, muted, logged;
    int16_t count;
    uint32_t seed;
} EncSeen;
static EncSeen enc;
enum { ENC_RAW = 9 + 8 };
static uint8_t enc_icons[2][ENC_RAW], enc_strip[5][ENC_RAW];

static uint8_t *enc_raw(uint8_t *img, uint16_t w, uint16_t h, uint8_t c)
{
    memset(img, 0, 9);
    img[4] = (uint8_t)w;
    img[6] = (uint8_t)h;
    memset(img + 9, c, (size_t)w * h);
    return img;
}

static void enc_anchor(void)
{
    if (!enc.armed || enc.seen || g_gui_status_layer == NULL || g_world.dgroup.combat_state != 0) {
        return;
    }
    enc.seen = true;
    enc.muted = true;
    enc.count = g_world.dgroup.story_count;
    enc.seed = g_rand.seed;
}

// The log's ": Encountered a " append flagged; true while the box of the encounter stands.
static bool enc_muted(const DomainEvent *ev)
{
    if (ev->kind == EV_LOG_APPEND && ev->text != NULL &&
        strncmp(ev->text, ": Encountered a ", 16) == 0) {
        enc.logged = true;
    }
    if (enc.muted && g_gui_status_layer == NULL) {
        enc.muted = false;
    }
    return enc.muted;
}

// The sandbox's file name copied into the current game.
static bool enc_copy(const char *name)
{
    char path[PATH_LEN + 16];
    snprintf(path, sizeof path, "%s/%s", game_dir(), name);
    size_t n = 0;
    void *b = host_load_file(path, &n);
    snprintf(path, sizeof path, "%s/%s", cur, name);
    bool ok = b != NULL && host_save_file(path, b, n);
    host_free(b);
    return ok;
}

// On a sandbox start: the current game's crew and party, CAPLOG.TMP fresh, the panel, the icons
// and the strip, the deep-space table (8 planets, none loaded), the anchor armed.
static bool enc_fixture(void)
{
    if (!enc_copy("DEFAULT.CRW") || !enc_copy("DEFAULT.PTY")) {
        return false;
    }
    (void)files_unlink("caplog.tmp");
    sysmenu_load();
    if (g_panel_last_button == NULL || g_sf3.combat_buttons == NULL) {
        return false;
    }
    g_sf3.icon_own_ship[0] = enc_raw(enc_icons[0], 2, 2, 0x5C);
    g_sf3.icon_enemy_ship[0] = enc_raw(enc_icons[1], 2, 2, 0x5D);
    for (int i = 0; i < 5; i++) {
        g_sf3.view_frame_images[i] =
            enc_raw(enc_strip[i], (uint16_t)(2 + i), 1, (uint8_t)(0x27 + i));
    }
    g_world.dgroup.planet_count = 8;
    memset(&enc, 0, sizeof enc);
    enc.armed = true;
    return true;
}

// SA-1 (sandbox: the real encounter, CP_225 EA-N): no sceptre: story_count 1 at the encounter's
// anchor, then 0; story_arg 0; the stage kept; the encounter finished (combat_state 1, its log
// line); no briefing line, no stub.
UTEST(nav, SA_1_no_sceptre)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin("sa1"));
    pim_default();
    current_game("sa1");
    ASSERT_TRUE(enc_fixture());
    WorldDgroup *d = &g_world.dgroup;
    d->story_stage = 5;
    d->story_arg = 1;
    d->story_count = 3;
    story_stage5_arrive();
    EXPECT_TRUE(enc.seen);
    EXPECT_EQ(N(1), N(enc.count));
    EXPECT_TRUE(enc.logged);
    EXPECT_EQ(N(1), N(d->combat_state));
    EXPECT_EQ(N(0), N(d->story_count));
    EXPECT_EQ(N(0), N(d->story_arg));
    EXPECT_EQ(N(5), N(d->story_stage));
    EXPECT_FALSE(line_seen);
}

// Slot k used: sys (1000 + k, 2000 + k), cells (3000 + k, 4000 + k), x, y (5000 + k, 6000 + k),
// the name "P<k>".
static void slot_used(int k)
{
    MAP_POI *p = &g_world.game.pois[k];
    memset(p, 0, sizeof *p);
    p->pos.sys_x = 1000 + k;
    p->pos.sys_y = 2000 + k;
    p->pos.cell_x = 3000 + k;
    p->pos.cell_y = 4000 + k;
    p->pos.x = 5000 + k;
    p->pos.y = 6000 + k;
    snprintf(p->name, sizeof p->name, "P%d", k);
}

static World sa_want;

// One sandboxed run: stage and story fields set, the call with Enter pressed until it returns,
// leftovers drained; then the expected World (slot written as the raid, stage + 1 wrapping,
// story_arg 0), "miss5", no stub, the palette, the DAC and the blocks as before.
static void sa_run(int *utest_result, int16_t stage, int slot)
{
    WorldDgroup *d = &g_world.dgroup;
    d->story_stage = stage;
    d->story_arg = 1;
    d->story_count = 3;
    memcpy(&sa_want, &g_world, sizeof sa_want);
    sa_want.dgroup.story_stage = (int16_t)(stage == 0x7FFF ? -32768 : stage + 1);
    sa_want.dgroup.story_arg = 0;
    MAP_POI *w = &sa_want.game.pois[slot];
    w->pos.sys_x = 411;
    w->pos.sys_y = 277;
    w->pos.cell_x = 0;
    w->pos.cell_y = 0;
    w->pos.x = 0;
    w->pos.y = 0;
    memcpy(w->name, "NEOGI RAID", 11);
    MAP_POI slot0 = g_world.game.pois[0];
    size_t live = mem_test_live();
    pressing = true;
    story_stage5_arrive();
    pressing = false;
    HostInput in;
    while (host_next_input(&in)) {
    }
    INPUT_EVENT ev;
    while (input_get(&ev) != 0) {
    }
    ASSERT_TRUE(line_seen);
    EXPECT_EQ(N((int16_t)(stage == 0x7FFF ? -32768 : stage + 1)), N(stage_at_line));
    EXPECT_EQ(N(1), N(arg_at_line));
    EXPECT_EQ(0, memcmp(&slot0, &slot0_at_line, sizeof slot0));
    EXPECT_STREQ("miss5", g_sprintf_buf);
    EXPECT_EQ(0, memcmp(&sa_want, &g_world, sizeof sa_want));
    for (int i = 0; i < 15; i++) {
        if (memcmp(&sa_want.game.pois[i], &g_world.game.pois[i], sizeof(MAP_POI)) != 0) {
            fprintf(stderr, "slot %d differs\n", i);
        }
    }
    EXPECT_EQ(0, memcmp(pal_saved, g_palette, sizeof pal_saved));
    EXPECT_EQ(0, memcmp(dac_saved, host_dac(), sizeof dac_saved));
    EXPECT_EQ(N(live), N(mem_test_live()));
}

#define SA_RUN(stage, slot) sa_run(utest_result, (stage), (slot))

// SA-2: the sceptre, every slot free: the stage 6 before the briefing, slot 0 the raid, the name's
// bytes 11-19 kept.
UTEST(nav, SA_2_sceptre)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin("sa2"));
    MAP_POI *p = &g_world.game.pois[0];
    p->pos.sys_y = 9;
    p->pos.cell_x = 1;
    p->pos.x = 2;
    memcpy(p->name, "ABCDEFGHIJKLMNOPQRS", 20);
    SA_RUN(5, 0);
    static const char name[20] = "NEOGI RAID\0LMNOPQRS";
    EXPECT_EQ(0, memcmp(name, g_world.game.pois[0].name, 20));
    EXPECT_EQ(N(3), N(g_world.dgroup.story_count));
}

// SA-3: the walk: (a) a slot free by sys_x, (b) by sys_y, (c) the 32-bit words, (d) slot 14, (e)
// none free: slot 14 overwritten, the cargo job past the 15 neither read nor written.
UTEST(nav, SA_3_walk)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin("sa3a"));
    for (int k = 0; k < 3; k++) {
        slot_used(k);
    }
    g_world.game.pois[3].pos.sys_y = 5;
    SA_RUN(5, 3);

    ASSERT_TRUE(sandbox_begin("sa3b"));
    for (int k = 0; k < 3; k++) {
        slot_used(k);
    }
    g_world.game.pois[3].pos.sys_x = 5;
    SA_RUN(5, 3);

    ASSERT_TRUE(sandbox_begin("sa3c"));
    g_world.game.pois[0].pos.sys_x = 0x10000;
    g_world.game.pois[0].pos.sys_y = 1;
    g_world.game.pois[1].pos.sys_x = 1;
    g_world.game.pois[1].pos.sys_y = 0x10000;
    SA_RUN(5, 2);

    ASSERT_TRUE(sandbox_begin("sa3d"));
    for (int k = 0; k < 14; k++) {
        slot_used(k);
    }
    SA_RUN(5, 14);

    ASSERT_TRUE(sandbox_begin("sa3e"));
    for (int k = 0; k < 15; k++) {
        slot_used(k);
    }
    memset(&g_world.game.cargo_job, 0xA5, sizeof g_world.game.cargo_job);
    SA_RUN(5, 14);
}

// SA-4: the stage's 16-bit wrap.
UTEST(nav, SA_4_stage_wrap)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_begin("sa4"));
    SA_RUN(0x7FFF, 0);
    EXPECT_EQ(N(-32768), N(g_world.dgroup.story_stage));
}
#else

// --------------------------------------------------- suite nav_exit: one process for each case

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

// The fatal rows' start: the program image, empty shutdown slots. [maintenance #389]
static void exit_begin(void)
{
    begin();
    shutdown_init();
}

// X-1: a planet past 7.
UTEST(nav_exit, X_1_planet_8)
{
    (void)utest_result;
    exit_begin();
    ts.nav_planet = 8;
    BorlandRand rng = {0x13};
    mark("X-1");
    course_set_to_planet(&tw, &tp, &ts, &rng);
    fatal_returned();
}

// X-2: a planet below -1.
UTEST(nav_exit, X_2_planet_minus_2)
{
    (void)utest_result;
    exit_begin();
    ts.nav_planet = -2;
    BorlandRand rng = {0x13};
    mark("X-2");
    course_set_to_planet(&tw, &tp, &ts, &rng);
    fatal_returned();
}

// X-3: a point past 14.
UTEST(nav_exit, X_3_poi_15)
{
    (void)utest_result;
    exit_begin();
    ts.nav_poi = 15;
    BorlandRand rng = {0x13};
    mark("X-3");
    course_set_to_poi(&tw, &tp, &ts, &rng);
    fatal_returned();
}

// X-4: a point below -1.
UTEST(nav_exit, X_4_poi_minus_2)
{
    (void)utest_result;
    exit_begin();
    ts.nav_poi = -2;
    BorlandRand rng = {0x13};
    mark("X-4");
    course_set_to_poi(&tw, &tp, &ts, &rng);
    fatal_returned();
}

// [DR-1.0.1 #167] X-5: captain_has_sceptre's block refused: error_exit(3Bh) (CP_167 C-2).
UTEST(nav_exit, X_5_sceptre_block)
{
    (void)utest_result;
    exit_begin();
    mem_test_fail_alloc(1);
    mark("X-5");
    (void)captain_has_sceptre();
    fatal_returned();
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_space_nav: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
