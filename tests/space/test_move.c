// [DR-1.0.1 #159] space.move (TA-1.0.1.6 §4.6, §8, AD-6, AD-8; GD-1.0.1 RL-1, RL-4, §13; coding
// plan CP_159 §4): game/space's positions, movement and the planets, space_pos_common_frame,
// space_object_move, planet_orbit_steps_due, planet_orbit_advance, ship_at_planet,
// planet_in_jam_path, ship_collision_test, ship_leave_planet and helm_idle (SJ_decomp
// src/sf3/CODE_09FC.c, CODE_0FC6.c, CODE_0BC5.c and SF3's disassembly; docs/game/sf3-combat.md
// "Movement, the clock and the planets", "Collisions", "Quirks"; CP_159 C-1 to C-9's readings
// written in as literals). No files, no time.
//
// Every case starts from the program image (begin) ([maintenance #389] no hook). tw and ts are a
// World and a scene state apart from g_world and g_sf3; the globals hold sentinels (g_world every
// byte 5Ah, turn_rate 9, g_rand's seed DEADBEEFh) that end asserts unchanged. Each row builds the
// World it expects from the one it starts with and compares the whole of it, so the fields a row
// does not name are asserted unchanged.
//
// Built a second time with SPACE_MOVE_EXITS as test_space_move_exits, whose move_exit cases end
// the process; CTest runs each through tests/app/expect_exit.cmake. Each case writes its marker
// "<ID> ok" to stderr before its fatal call, and "returned" and exit 99 after it. main refuses to
// run without SDL's dummy video driver, which keeps every fatal's box on stderr.
//
// [maintenance #389] space_unported and its test hook are gone with the last stub (TA-1.0.1.6 §4.8,
// §4.9; coding plan CP_389 D-2): the hook, its log or count and the checks that read it go. The
// paragraphs above that name the hook or a stub describe the file before #389.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "engine/proc/proc.h"
#include "engine/tick/tick.h"
#include "engine/util/util.h" // [DR-1.0.1 #171] fix_sin, fix_cos (LP-7)
#include "game/shared/shared.h"
#include "game/space/space.h"
#include "game/world/world.h"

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

// ---------------------------------------------------------------------------------- the start

static World tw;
static Sf3SceneState ts;

#ifndef SPACE_MOVE_EXITS
// The globals' sentinels as begin left them (the exits build reads none).
static World world_before;
static Sf3SceneState sf3_before;
static uint32_t seed_before;
// The World a row expects.
static World want;
#endif

// The program image, tw and ts zero, the globals' sentinels. [maintenance #389]
static void begin(void)
{
    tick_reset();
    world_reset();
    shared_reset();
    space_reset();
    memset(&tw, 0, sizeof tw);
    memset(&ts, 0, sizeof ts);
    memset(&g_world, 0x5A, sizeof g_world);
    g_sf3.turn_rate = 9;
    g_rand.seed = 0xDEADBEEFu;
#ifndef SPACE_MOVE_EXITS
    memcpy(&world_before, &g_world, sizeof world_before);
    memcpy(&sf3_before, &g_sf3, sizeof sf3_before);
    seed_before = g_rand.seed;
#endif
}

// A position as (x, y, cell_x, cell_y, sys_x, sys_y).
static SPACE_POS pos6(int32_t x, int32_t y, int32_t cell_x, int32_t cell_y, int32_t sys_x,
                      int32_t sys_y)
{
    SPACE_POS p = {x, y, cell_x, cell_y, sys_x, sys_y};
    return p;
}

#ifndef SPACE_MOVE_EXITS

// A 32-bit sum as the original's registers wrap it.
static int32_t wrap_add(int32_t a, int32_t b)
{
    uint32_t v = (uint32_t)a + (uint32_t)b;
    return v < 0x80000000u ? (int32_t)v : -(int32_t)~v - 1;
}

// What every case ends with: the globals as begin left them, no stub reached.
static void end(int *utest_result)
{
    EXPECT_EQ(0, memcmp(&world_before, &g_world, sizeof world_before));
    EXPECT_EQ(0, memcmp(&sf3_before, &g_sf3, sizeof sf3_before));
    EXPECT_EQ(N(seed_before), N(g_rand.seed));
}

#define END() end(utest_result)

// want = tw as it is now; the row then writes what it expects into want.
static void want_now(void) { memcpy(&want, &tw, sizeof want); }

// tw equals want; the first differing byte's offset on stderr if not.
static bool world_is(const char *id)
{
    const unsigned char *a = (const unsigned char *)&tw;
    const unsigned char *b = (const unsigned char *)&want;
    for (size_t i = 0; i < sizeof tw; i++) {
        if (a[i] != b[i]) {
            fprintf(stderr, "%s: World differs at +%04zX: %02X, want %02X\n", id, i, a[i], b[i]);
            return false;
        }
    }
    return true;
}

#define WORLD_IS(id) EXPECT_TRUE(world_is(id))

// The position equals want; both on stderr if not.
static bool pos_is(const char *id, const SPACE_POS *got, SPACE_POS w)
{
    bool ok = got->x == w.x && got->y == w.y && got->cell_x == w.cell_x &&
              got->cell_y == w.cell_y && got->sys_x == w.sys_x && got->sys_y == w.sys_y;
    if (!ok) {
        fprintf(stderr, "%s: (%ld, %ld, %ld, %ld, %ld, %ld), want (%ld, %ld, %ld, %ld, %ld, %ld)\n",
                id, (long)got->x, (long)got->y, (long)got->cell_x, (long)got->cell_y,
                (long)got->sys_x, (long)got->sys_y, (long)w.x, (long)w.y, (long)w.cell_x,
                (long)w.cell_y, (long)w.sys_x, (long)w.sys_y);
    }
    return ok;
}

#define POS_IS(id, got, ...) EXPECT_TRUE(pos_is(id, got, pos6(__VA_ARGS__)))

// ------------------------------------------------------------------------- space_pos_common_frame

// The four results of a against b, with a and b unchanged.
static bool frame_is(const char *id, SPACE_POS a, SPACE_POS b, int32_t wax, int32_t way,
                     int32_t wbx, int32_t wby)
{
    SPACE_POS a0 = a;
    SPACE_POS b0 = b;
    int32_t ax = 11;
    int32_t ay = 12;
    int32_t bx = 13;
    int32_t by = 14;
    space_pos_common_frame(&a, &b, &ax, &ay, &bx, &by);
    bool ok = ax == wax && ay == way && bx == wbx && by == wby && memcmp(&a, &a0, sizeof a) == 0 &&
              memcmp(&b, &b0, sizeof b) == 0;
    if (!ok) {
        fprintf(stderr, "%s: (%ld, %ld, %ld, %ld), want (%ld, %ld, %ld, %ld)\n", id, (long)ax,
                (long)ay, (long)bx, (long)by, (long)wax, (long)way, (long)wbx, (long)wby);
    }
    return ok;
}

#define A_POS pos6(100, -200, 5, 6, 7, 8)

// CF-1: the same system and cells: both x, y.
UTEST(move, CF_1_same_cell)
{
    begin();
    EXPECT_TRUE(frame_is("CF-1", A_POS, pos6(-300, 400, 5, 6, 7, 8), 100, -200, -300, 400));
    END();
}

// CF-2: the neighbour cells: b's x, y moved by (int)50000 (GD:RL-1's quirk), each axis alone.
UTEST(move, CF_2_neighbours)
{
    begin();
    EXPECT_TRUE(frame_is("CF-2 a", A_POS, pos6(1000, 1000, 6, 5, 7, 8), 100, -200, -16536, 16536));
    EXPECT_TRUE(frame_is("CF-2 b", A_POS, pos6(1000, 1000, 4, 7, 7, 8), 100, -200, 16536, -16536));
    EXPECT_TRUE(frame_is("CF-2 c", A_POS, pos6(1000, 1000, 5, 7, 7, 8), 100, -200, 1000, -16536));
    EXPECT_TRUE(frame_is("CF-2 d", A_POS, pos6(1000, 1000, 6, 6, 7, 8), 100, -200, -16536, 1000));
    END();
}

// CF-3: cells 2 apart on one axis: the four cells.
UTEST(move, CF_3_far_cells)
{
    begin();
    EXPECT_TRUE(frame_is("CF-3 a", A_POS, pos6(1000, 1000, 7, 6, 7, 8), 5, 6, 7, 6));
    EXPECT_TRUE(frame_is("CF-3 b", A_POS, pos6(1000, 1000, 3, 6, 7, 8), 5, 6, 3, 6));
    EXPECT_TRUE(frame_is("CF-3 c", A_POS, pos6(1000, 1000, 5, 8, 7, 8), 5, 6, 5, 8));
    EXPECT_TRUE(frame_is("CF-3 d", A_POS, pos6(1000, 1000, 5, 4, 7, 8), 5, 6, 5, 4));
    END();
}

// CF-4: another system on either axis, the cells equal: the four sys.
UTEST(move, CF_4_other_system)
{
    begin();
    EXPECT_TRUE(frame_is("CF-4 a", A_POS, pos6(1000, 1000, 5, 6, 9, 8), 7, 8, 9, 8));
    EXPECT_TRUE(frame_is("CF-4 b", A_POS, pos6(1000, 1000, 5, 6, 7, 9), 7, 8, 7, 9));
    END();
}

// CF-5: a cell difference of 80000000h, which labs leaves negative, passes the near test.
UTEST(move, CF_5_labs_min)
{
    begin();
    EXPECT_TRUE(frame_is("CF-5", pos6(100, -200, 0x40000000, 6, 7, 8),
                         pos6(1000, 1000, -0x40000000, 6, 7, 8), 100, -200, 16536, 1000));
    END();
}

// CF-6: the moves wrap at 32 bits.
UTEST(move, CF_6_wrap)
{
    begin();
    EXPECT_TRUE(frame_is("CF-6 a", A_POS, pos6(INT32_MAX, INT32_MIN, 4, 7, 7, 8), 100, -200,
                         -2147468113, 2147468112));
    EXPECT_TRUE(frame_is("CF-6 b", A_POS, pos6(INT32_MIN, INT32_MAX, 6, 5, 7, 8), 100, -200,
                         2147468112, -2147468113));
    END();
}

// ------------------------------------------------------------------------- space_object_move

// An object at pos with speed, heading and mode, every other field set to a value of its own.
static SPACE_OBJECT object(SPACE_POS pos, int16_t speed, int16_t heading, int16_t mode)
{
    SPACE_OBJECT o;
    memset(&o, 0, sizeof o);
    o.pos = pos;
    o.speed = speed;
    o.heading = heading;
    o.spelljamming = mode;
    o.alt = 21;
    o.unknown_20 = 22;
    o.size = 23;
    o.unknown_24 = 24;
    o.view = 25;
    o.kind = 26;
    o.active = 27;
    o.frame = 28;
    return o;
}

// One step of o: its position becomes want, every other field kept.
static bool move_is(const char *id, SPACE_OBJECT o, SPACE_POS w)
{
    SPACE_OBJECT expect = o;
    expect.pos = w;
    space_object_move(&o);
    bool ok = memcmp(&o, &expect, sizeof o) == 0;
    if (!ok) {
        pos_is(id, &o.pos, w);
        fprintf(stderr, "%s: the object differs\n", id);
    }
    return ok;
}

#define MOVE_IS(id, o, ...) EXPECT_TRUE(move_is(id, o, pos6(__VA_ARGS__)))

// MV-1: mode 0, the speed one further from 0, on x and y.
UTEST(move, MV_1_mode_0)
{
    begin();
    SPACE_POS p = pos6(100, 200, 0, 0, 0, 0);
    MOVE_IS("MV-1 a", object(p, 0, 0x80, 0), 100, 200, 0, 0, 0, 0);
    MOVE_IS("MV-1 b", object(p, 1, 0x80, 0), 101, 201, 0, 0, 0, 0);
    MOVE_IS("MV-1 c", object(p, -1, 0x80, 0), 98, 198, 0, 0, 0, 0);
    MOVE_IS("MV-1 d", object(p, 1, 0x3FF, 0), 99, 202, 0, 0, 0, 0);
    MOVE_IS("MV-1 e", object(p, 0x105, 0x2AA, 0), -127, 68, 0, 0, 0, 0);
    END();
}

// MV-2: modes 1-2 on the cells, 3-4 on the sys, 5 and the negatives nothing.
UTEST(move, MV_2_modes)
{
    begin();
    MOVE_IS("MV-2 a", object(pos6(0, 0, 10, 20, 0, 0), 15, 0x80, 1), 0, 0, 20, 30, 0, 0);
    MOVE_IS("MV-2 b", object(pos6(0, 0, 10, 20, 0, 0), -15, 0x80, 2), 0, 0, -1, 9, 0, 0);
    MOVE_IS("MV-2 c", object(pos6(0, 0, 0, 0, 5, 6), 2, 0x3FF, 3), 0, 0, 0, 0, 4, 8);
    MOVE_IS("MV-2 d", object(pos6(0, 0, 0, 0, 5, 6), 24, 0x2AA, 4), 0, 0, 0, 0, -16, -7);
    MOVE_IS("MV-2 e", object(pos6(7, 0, 0, 0, 5, 6), 24, 0x2AA, 5), 7, 0, 0, 0, 5, 6);
    MOVE_IS("MV-2 f", object(pos6(7, 0, 0, 0, 5, 6), 24, 0x2AA, -1), 7, 0, 0, 0, 5, 6);
    END();
}

// MV-3: the carries at +-25000 / +-25001 on each level, chained once.
UTEST(move, MV_3_carries)
{
    begin();
    MOVE_IS("MV-3 a", object(pos6(25000, -25000, 0, 0, 0, 0), 0, 0, 0), 25000, -25000, 0, 0, 0, 0);
    MOVE_IS("MV-3 b", object(pos6(25001, -25001, 0, 0, 0, 0), 0, 0, 0), -25000, 25000, 1, -1, 0, 0);
    MOVE_IS("MV-3 c", object(pos6(-25001, 25001, 0, 0, 0, 0), 0, 0, 0), 25000, -25000, -1, 1, 0, 0);
    MOVE_IS("MV-3 d", object(pos6(30000, 0, 0, 0, 0, 0), 0, 0, 0), -25000, 0, 1, 0, 0, 0);
    MOVE_IS("MV-3 e", object(pos6(-30000, 0, 0, 0, 0, 0), 0, 0, 0), 25000, 0, -1, 0, 0, 0);
    MOVE_IS("MV-3 f", object(pos6(0, 0, 25000, -25000, 1, 1), 0, 0, 0), 0, 0, 25000, -25000, 1, 1);
    MOVE_IS("MV-3 g", object(pos6(0, 0, 25001, -25001, 0, 0), 0, 0, 0), 0, 0, -25000, 25000, 1, -1);
    MOVE_IS("MV-3 h", object(pos6(0, 0, -25001, 25001, 0, 0), 0, 0, 0), 0, 0, 25000, -25000, -1, 1);
    MOVE_IS("MV-3 i", object(pos6(25001, 0, 25000, 0, 3, 0), 0, 0, 0), -25000, 0, -25000, 0, 4, 0);
    MOVE_IS("MV-3 j", object(pos6(0, -25001, 0, -25000, 0, 3), 0, 0, 0), 0, 25000, 0, 25000, 0, 2);
    END();
}

// MV-4: the step's add wraps at 32 bits, then the carry.
UTEST(move, MV_4_wrap)
{
    begin();
    MOVE_IS("MV-4", object(pos6(INT32_MAX, 0, 0, 0, 0, 0), 0x105, 0x100, 0), 25000, 0, -1, 0, 0, 0);
    END();
}

// ------------------------------------------------------------------------- planet_orbit_steps_due

// tw's planet with unit, period and orbit date (y, d, h, m), the clock (year, day, hour, minute):
// the steps due, tw unchanged.
static bool due_is(const char *id, int16_t planet, int16_t unit, int16_t period,
                   const int16_t orbit[4], const int16_t clock[4], int16_t expect)
{
    PLANET *p = &tw.dgroup.planets[planet];
    p->period_unit = unit;
    p->period = period;
    p->orbit_year = orbit[0];
    p->orbit_day = orbit[1];
    p->orbit_hour = orbit[2];
    p->orbit_minute = orbit[3];
    tw.dgroup.year = clock[0];
    tw.dgroup.day = clock[1];
    tw.dgroup.hour = clock[2];
    tw.dgroup.minute = clock[3];
    want_now();
    int16_t got = planet_orbit_steps_due(&tw, planet);
    bool ok = world_is(id) && got == expect;
    if (got != expect) {
        fprintf(stderr, "%s: %d, want %d\n", id, got, expect);
    }
    return ok;
}

#define DATE(y, d, h, m) ((const int16_t[4]){(y), (d), (h), (m)})
#define DUE_IS(id, planet, unit, period, orbit, clock, expect)                                     \
    EXPECT_TRUE(due_is(id, planet, unit, period, orbit, clock, expect))

// SD-1: minutes, a 1440-minute day (GD §13), period - 1 / period, 1023 / 1024 steps.
UTEST(move, SD_1_minutes)
{
    begin();
    DUE_IS("SD-1 a", 7, 1, 42, DATE(0, 0, 0, 0), DATE(1, 2, 3, 4), 299);
    DUE_IS("SD-1 b", 7, 1, 42, DATE(0, 0, 0, 0), DATE(0, 0, 0, 41), 0);
    DUE_IS("SD-1 c", 7, 1, 42, DATE(0, 0, 0, 0), DATE(0, 0, 0, 42), 1);
    DUE_IS("SD-1 d", 7, 1, 1, DATE(0, 0, 0, 0), DATE(0, 1, 0, 0), 416);
    DUE_IS("SD-1 e", 7, 1, 1, DATE(0, 0, 0, 0), DATE(0, 0, 1, 0), 60);
    DUE_IS("SD-1 f", 7, 1, 1, DATE(0, 0, 0, 0), DATE(0, 0, 0, 1024), 0);
    DUE_IS("SD-1 g", 7, 1, 1, DATE(0, 0, 0, 0), DATE(0, 0, 0, 1025), 1);
    END();
}

// SD-2: hours.
UTEST(move, SD_2_hours)
{
    begin();
    DUE_IS("SD-2 a", 7, 2, 6, DATE(0, 0, 0, 0), DATE(1, 2, 3, 0), 444);
    DUE_IS("SD-2 b", 7, 2, 6, DATE(0, 0, 0, 0), DATE(0, 0, 5, 59), 0);
    DUE_IS("SD-2 c", 7, 2, 6, DATE(0, 0, 0, 0), DATE(0, 0, 6, 0), 1);
    END();
}

// SD-3: days; planet 0.
UTEST(move, SD_3_days)
{
    begin();
    DUE_IS("SD-3 a", 7, 3, 2, DATE(0, 0, 0, 0), DATE(1, 2, 23, 59), 183);
    DUE_IS("SD-3 b", 7, 3, 2, DATE(0, 0, 0, 0), DATE(0, 1, 0, 0), 0);
    DUE_IS("SD-3 c", 7, 3, 2, DATE(0, 0, 0, 0), DATE(0, 2, 0, 0), 1);
    DUE_IS("SD-3 d", 0, 3, 2, DATE(0, 0, 0, 0), DATE(0, 2, 0, 0), 1);
    END();
}

// SD-4: negative quotients truncate, & 3FFh; a negative period.
UTEST(move, SD_4_negative)
{
    begin();
    DUE_IS("SD-4 a", 7, 1, 42, DATE(0, 0, 0, 1), DATE(0, 0, 0, 0), 0);
    DUE_IS("SD-4 b", 7, 1, 42, DATE(0, 0, 0, 42), DATE(0, 0, 0, 0), 1023);
    DUE_IS("SD-4 c", 7, 3, -7, DATE(0, 0, 0, 0), DATE(0, 100, 0, 0), 1010);
    END();
}

// SD-5: the year's difference in 16 bits (7FFFh - -8000h is -1).
UTEST(move, SD_5_year_wrap)
{
    begin();
    DUE_IS("SD-5", 7, 1, 7, DATE(-32768, 0, 0, 0), DATE(0x7FFF, 0, 0, 0), 691);
    END();
}

// SD-6: each date field against its own.
UTEST(move, SD_6_fields)
{
    begin();
    DUE_IS("SD-6", 7, 2, 1, DATE(1, 2, 3, 4), DATE(1, 3, 3, 4), 24);
    END();
}

// ------------------------------------------------------------------------- planet_orbit_advance

// tw's planet 2 at orbit 1280, angle 350, sys (100, 100), cells and x, y of its own; the clock
// (3, 4, 5, 6), second 7, frame 8; the ship at sys (100, 101).
static PLANET *orbit_base(void)
{
    PLANET *p = &tw.dgroup.planets[2];
    p->pos = pos6(31, 32, 33, 34, 100, 100);
    p->orbit = 1280;
    p->angle = 350;
    p->period = 9;
    p->period_unit = 3;
    p->color = 5;
    tw.dgroup.year = 3;
    tw.dgroup.day = 4;
    tw.dgroup.hour = 5;
    tw.dgroup.minute = 6;
    tw.dgroup.second = 7;
    tw.dgroup.frame_count = 8;
    tw.dgroup.ship_obj.pos = pos6(41, 42, 43, 44, 100, 101);
    tw.dgroup.enemy_obj.pos = pos6(51, 52, 53, 54, 9, 9);
    return p;
}

// want's planet 2 after an advance to angle and sys, its orbit date the clock's.
static void want_planet(int16_t angle, int32_t sys_x, int32_t sys_y)
{
    PLANET *p = &want.dgroup.planets[2];
    p->angle = angle;
    p->pos.sys_x = sys_x;
    p->pos.sys_y = sys_y;
    p->orbit_year = tw.dgroup.year;
    p->orbit_day = tw.dgroup.day;
    p->orbit_hour = tw.dgroup.hour;
    p->orbit_minute = tw.dgroup.minute;
    p->orbit_second = tw.dgroup.second;
    p->orbit_frame = tw.dgroup.frame_count;
}

// OA-1: TORIL's first step (S1.GSF: 1068, -704, truncated toward 0).
UTEST(move, OA_1_toril)
{
    begin();
    orbit_base();
    want_now();
    want_planet(351, 1068, -704);
    planet_orbit_advance(&tw, 2, 1);
    WORLD_IS("OA-1");
    EXPECT_EQ(N(3), N(tw.dgroup.planets[2].orbit_year));
    EXPECT_EQ(N(8), N(tw.dgroup.planets[2].orbit_frame));
    END();
}

// OA-2: the angle wraps at 3FFh; a step of 3FFh; no step.
UTEST(move, OA_2_angles)
{
    begin();
    PLANET *p = orbit_base();
    p->angle = 1020;
    want_now();
    want_planet(6, 47, 1279);
    planet_orbit_advance(&tw, 2, 10);
    WORLD_IS("OA-2 a");
    p->orbit = 320;
    p->angle = 0;
    want_now();
    want_planet(1023, -1, 320);
    planet_orbit_advance(&tw, 2, 0x3FF);
    WORLD_IS("OA-2 b");
    p->orbit = 640;
    p->angle = 300;
    want_now();
    want_planet(300, 616, -170);
    planet_orbit_advance(&tw, 2, 0);
    WORLD_IS("OA-2 c");
    END();
}

// OA-3: our ship in the planet's old square takes the new sys with all 12 debris, the enemy only
// when present; cells kept.
UTEST(move, OA_3_ship_follows)
{
    for (int present = 0; present <= 1; present++) {
        begin();
        orbit_base();
        tw.dgroup.ship_obj.pos = pos6(41, 42, 11, 12, 100, 100);
        for (int i = 0; i < 12; i++) {
            tw.dgroup.debris[i].pos = pos6(i, i, i, i, -i, 50 + i);
        }
        tw.dgroup.enemy_present = (uint8_t)present;
        want_now();
        want_planet(351, 1068, -704);
        want.dgroup.ship_obj.pos.sys_x = 1068;
        want.dgroup.ship_obj.pos.sys_y = -704;
        for (int i = 0; i < 12; i++) {
            want.dgroup.debris[i].pos.sys_x = 1068;
            want.dgroup.debris[i].pos.sys_y = -704;
        }
        if (present != 0) {
            want.dgroup.enemy_obj.pos.sys_x = 1068;
            want.dgroup.enemy_obj.pos.sys_y = -704;
        }
        planet_orbit_advance(&tw, 2, 1);
        WORLD_IS(present != 0 ? "OA-3 present" : "OA-3 absent");
        POS_IS("OA-3 debris 11", &tw.dgroup.debris[11].pos, 11, 11, 11, 11, 1068, -704);
        POS_IS("OA-3 ship", &tw.dgroup.ship_obj.pos, 41, 42, 11, 12, 1068, -704);
        END();
    }
}

// OA-4: a ship in another square on either axis stays.
UTEST(move, OA_4_ship_elsewhere)
{
    begin();
    orbit_base();
    tw.dgroup.enemy_present = 1;
    tw.dgroup.ship_obj.pos.sys_x = 100;
    tw.dgroup.ship_obj.pos.sys_y = 7;
    want_now();
    want_planet(351, 1068, -704);
    planet_orbit_advance(&tw, 2, 1);
    WORLD_IS("OA-4 a");
    tw.dgroup.planets[2].pos.sys_x = 100;
    tw.dgroup.planets[2].pos.sys_y = 100;
    tw.dgroup.planets[2].angle = 350;
    tw.dgroup.ship_obj.pos.sys_x = 7;
    tw.dgroup.ship_obj.pos.sys_y = 100;
    want_now();
    want_planet(351, 1068, -704);
    planet_orbit_advance(&tw, 2, 1);
    WORLD_IS("OA-4 b");
    END();
}

// ------------------------------------------------------------------------- ship_at_planet

// tw's planet 3 at sys (10, 20), cells (1000, -2000); the ship in its square at cells + (dx, dy).
static void at_base(int32_t dx, int32_t dy)
{
    tw.dgroup.planets[3].pos = pos6(1, 2, 1000, -2000, 10, 20);
    tw.dgroup.ship_obj.pos = pos6(3, 4, wrap_add(1000, dx), wrap_add(-2000, dy), 10, 20);
}

// ship_at_planet(3, divisor, margin) is expect, tw unchanged.
static bool at_is(const char *id, int32_t divisor, int32_t margin, int16_t expect)
{
    want_now();
    int16_t got = ship_at_planet(&tw, 3, divisor, margin);
    if (got != expect) {
        fprintf(stderr, "%s: %d, want %d\n", id, got, expect);
    }
    return world_is(id) && got == expect;
}

#define AT_IS(id, dx, dy, divisor, margin, expect)                                                 \
    do {                                                                                           \
        at_base(dx, dy);                                                                           \
        EXPECT_TRUE(at_is(id, divisor, margin, expect));                                           \
    } while (0)

// AP-1: another square on either axis.
UTEST(move, AP_1_other_square)
{
    begin();
    at_base(0, 0);
    tw.dgroup.ship_obj.pos.sys_x = 11;
    EXPECT_TRUE(at_is("AP-1 a", 2, 0, 0));
    at_base(0, 0);
    tw.dgroup.ship_obj.pos.sys_y = 21;
    EXPECT_TRUE(at_is("AP-1 b", 2, 0, 0));
    END();
}

// AP-2: the docking range: dist_approx 63 / 64 on both signs, a diagonal.
UTEST(move, AP_2_range)
{
    begin();
    AT_IS("AP-2 a", 63, 0, 2, 0, 1);
    AT_IS("AP-2 b", 64, 0, 2, 0, 0);
    AT_IS("AP-2 c", -63, 0, 2, 0, 1);
    AT_IS("AP-2 d", -64, 0, 2, 0, 0);
    AT_IS("AP-2 e", 60, 12, 2, 0, 1);
    AT_IS("AP-2 f", 60, 16, 2, 0, 0);
    END();
}

// AP-3: the margin taken only when the quotient is above it.
UTEST(move, AP_3_margin)
{
    begin();
    AT_IS("AP-3 a", 41, 0, 1, 10, 1);
    AT_IS("AP-3 b", 42, 0, 1, 10, 0);
    AT_IS("AP-3 c", 40, 0, 1, 40, 0);
    AT_IS("AP-3 d", 41, 0, 1, 40, 1);
    AT_IS("AP-3 e", 71, 0, 1, 40, 1);
    AT_IS("AP-3 f", 72, 0, 1, 40, 0);
    END();
}

// AP-4: a divisor of -1, also on dist_approx's 80000000h, which wraps.
UTEST(move, AP_4_divisor_minus_1)
{
    begin();
    AT_IS("AP-4 a", 1000, 0, -1, 0, 1);
    AT_IS("AP-4 b", INT32_MAX, 4, -1, 0, 1);
    END();
}

// AP-5: a divisor of 0 in another square is never reached.
UTEST(move, AP_5_divisor_0_elsewhere)
{
    begin();
    at_base(0, 0);
    tw.dgroup.ship_obj.pos.sys_x = 11;
    EXPECT_TRUE(at_is("AP-5", 0, 0, 0));
    END();
}

// ------------------------------------------------------------------------- planet_in_jam_path

// tw's planet 4 at sys (5, 5), cells (300, 300) (never read); the ship in its square at cells
// (cx, cy) with heading and speed: planet_in_jam_path(4) is expect, tw unchanged.
static bool jam_is(const char *id, int32_t cx, int32_t cy, int16_t heading, int16_t speed,
                   int16_t expect)
{
    tw.dgroup.planets[4].pos = pos6(1, 2, 300, 300, 5, 5);
    tw.dgroup.ship_obj.pos = pos6(3, 4, cx, cy, 5, 5);
    tw.dgroup.ship_obj.heading = heading;
    tw.dgroup.ship_obj.speed = speed;
    want_now();
    int16_t got = planet_in_jam_path(&tw, 4);
    if (got != expect) {
        fprintf(stderr, "%s: %d, want %d\n", id, got, expect);
    }
    return world_is(id) && got == expect;
}

#define JAM_IS(id, cx, cy, heading, speed, expect)                                                 \
    EXPECT_TRUE(jam_is(id, cx, cy, heading, speed, expect))

// JP-1: another square.
UTEST(move, JP_1_other_square)
{
    begin();
    tw.dgroup.planets[4].pos = pos6(1, 2, 300, 300, 5, 5);
    tw.dgroup.ship_obj.pos = pos6(3, 4, 0, -1, 6, 5);
    tw.dgroup.ship_obj.speed = 15;
    want_now();
    EXPECT_EQ(N(0), N(planet_in_jam_path(&tw, 4)));
    WORLD_IS("JP-1");
    END();
}

// JP-2: heading 0: ahead 1 to speed - 1, across within 16.
UTEST(move, JP_2_heading_0)
{
    begin();
    JAM_IS("JP-2 a", 0, 0, 0, 15, 0);
    JAM_IS("JP-2 b", 0, -1, 0, 15, 1);
    JAM_IS("JP-2 c", 0, -14, 0, 15, 1);
    JAM_IS("JP-2 d", 0, -15, 0, 15, 0);
    JAM_IS("JP-2 e", 16, -5, 0, 15, 1);
    JAM_IS("JP-2 f", 17, -5, 0, 15, 0);
    JAM_IS("JP-2 g", -16, -5, 0, 15, 1);
    JAM_IS("JP-2 h", -17, -5, 0, 15, 0);
    END();
}

// JP-3: heading 100h (east): the planet ahead to the east only.
UTEST(move, JP_3_heading_east)
{
    begin();
    JAM_IS("JP-3 a", -10, 0, 0x100, 15, 1);
    JAM_IS("JP-3 b", 10, 0, 0x100, 15, 0);
    JAM_IS("JP-3 c", 0, -10, 0x100, 15, 0);
    END();
}

// JP-4: heading 80h: the arithmetic shift gives x' -17 (truncation would give -16); ahead and
// behind.
UTEST(move, JP_4_rounding)
{
    begin();
    JAM_IS("JP-4 a", 1, -22, 0x80, 250, 0);
    JAM_IS("JP-4 b", 0, -22, 0x80, 250, 1);
    JAM_IS("JP-4 c", -7, -7, 0x80, 15, 1);
    JAM_IS("JP-4 d", 7, 7, 0x80, 15, 0);
    END();
}

// JP-5: a speed of 0 or below holds nothing.
UTEST(move, JP_5_speed)
{
    begin();
    JAM_IS("JP-5 a", 0, -5, 0, 0, 0);
    JAM_IS("JP-5 b", 0, -5, 0, -5, 0);
    END();
}

// ------------------------------------------------------------------------- ship_collision_test

// tw: the ship at sys (2, 3), cells (4, 5), x, y 0; planets 0 and 1 elsewhere, planet_count 2;
// debris_max 3; collision 9, collision_debris 77.
static void coll_base(void)
{
    tw.dgroup.ship_obj.pos = pos6(0, 0, 4, 5, 2, 3);
    tw.dgroup.planets[0].pos = pos6(0, 0, 4, 5, 50, 50);
    tw.dgroup.planets[1].pos = pos6(0, 0, 4, 5, 51, 50);
    tw.dgroup.planet_count = 2;
    tw.dgroup.debris_max = 3;
    tw.game.collision = 9;
    tw.game.collision_debris = 77;
}

// Debris i qualifying at x (view 1, speed 1, size 1101, our square and cell), active 7.
static SPACE_OBJECT *coll_debris(int i, int32_t x)
{
    SPACE_OBJECT *o = &tw.dgroup.debris[i];
    o->pos = pos6(x, 0, 4, 5, 2, 3);
    o->view = 1;
    o->speed = 1;
    o->size = 1101;
    o->active = 7;
    return o;
}

// The enemy present in our square and cell at x.
static void coll_enemy(int32_t x)
{
    tw.dgroup.enemy_present = 1;
    tw.dgroup.enemy_obj.pos = pos6(x, 0, 4, 5, 2, 3);
}

// ship_collision_test(range, min_size) returns ret with want's collision fields; tw is want.
static bool coll_is(const char *id, int32_t range, int16_t min_size, int16_t ret, uint8_t coll)
{
    want.game.collision = coll;
    int16_t got = ship_collision_test(&tw, range, min_size);
    if (got != ret) {
        fprintf(stderr, "%s: returned %d, want %d\n", id, got, ret);
    }
    return world_is(id) && got == ret;
}

// CT-1: nothing near: collision 0, 1 returned, collision_debris kept.
UTEST(move, CT_1_nothing)
{
    begin();
    coll_base();
    want_now();
    EXPECT_TRUE(coll_is("CT-1", 140, 1100, 1, 0));
    END();
}

// CT-2: the enemy: range - 1 / range; absent; two cells away; the neighbour cell by the 50000
// quirk (-15536 + 15500: 36 away); another square.
UTEST(move, CT_2_enemy)
{
    begin();
    coll_base();
    coll_enemy(139);
    want_now();
    EXPECT_TRUE(coll_is("CT-2 a", 140, 1100, 0, 1));
    coll_base();
    coll_enemy(140);
    want_now();
    EXPECT_TRUE(coll_is("CT-2 b", 140, 1100, 1, 0));
    coll_base();
    coll_enemy(0);
    tw.dgroup.enemy_present = 0;
    want_now();
    EXPECT_TRUE(coll_is("CT-2 c", 140, 1100, 1, 0));
    coll_base();
    coll_enemy(0);
    tw.dgroup.enemy_obj.pos.cell_x = 6;
    want_now();
    EXPECT_TRUE(coll_is("CT-2 d", 140, 1100, 1, 0));
    coll_base();
    coll_enemy(-15500);
    tw.dgroup.enemy_obj.pos.cell_x = 5;
    want_now();
    EXPECT_TRUE(coll_is("CT-2 e", 140, 1100, 0, 1));
    coll_base();
    coll_enemy(0);
    tw.dgroup.enemy_obj.pos.sys_y = 4;
    want_now();
    EXPECT_TRUE(coll_is("CT-2 f", 140, 1100, 1, 0));
    END();
}

// CT-3: a debris hit and each condition that keeps it out; the activity range 4499 / 4500.
UTEST(move, CT_3_debris)
{
    begin();
    coll_base();
    coll_debris(0, 100);
    want_now();
    want.dgroup.debris[0].active = 1;
    want.game.collision_debris = 0;
    EXPECT_TRUE(coll_is("CT-3 hit", 140, 1100, 0, 2));
    END();

    struct {
        const char *id;
        int32_t cell_y, x;
        int16_t size, view, speed;
        uint8_t active;
    } rows[] = {{"CT-3 size", 5, 100, 1100, 1, 1, 7},  {"CT-3 view", 5, 100, 1101, 0, 1, 7},
                {"CT-3 speed", 5, 100, 1101, 1, 0, 7}, {"CT-3 cell", 6, 100, 1101, 1, 1, 7},
                {"CT-3 140", 5, 140, 1101, 1, 1, 1},   {"CT-3 4499", 5, 4499, 1101, 1, 1, 1},
                {"CT-3 4500", 5, 4500, 1101, 1, 1, 0}};
    for (size_t r = 0; r < sizeof rows / sizeof rows[0]; r++) {
        begin();
        coll_base();
        SPACE_OBJECT *o = coll_debris(0, rows[r].x);
        o->size = rows[r].size;
        o->view = rows[r].view;
        o->speed = rows[r].speed;
        o->pos.cell_y = rows[r].cell_y;
        want_now();
        want.dgroup.debris[0].active = rows[r].active;
        EXPECT_TRUE(coll_is(rows[r].id, 140, 1100, 1, 0));
        END();
    }
}

// CT-4: the debris range halved above 500.
UTEST(move, CT_4_debris_range)
{
    struct {
        const char *id;
        int32_t range, x;
        bool hit;
    } rows[] = {{"CT-4 a", 5000, 2499, true}, {"CT-4 b", 5000, 2500, false},
                {"CT-4 c", 500, 499, true},   {"CT-4 d", 500, 500, false},
                {"CT-4 e", 501, 249, true},   {"CT-4 f", 501, 250, false}};
    for (size_t r = 0; r < sizeof rows / sizeof rows[0]; r++) {
        begin();
        coll_base();
        coll_debris(0, rows[r].x);
        want_now();
        want.dgroup.debris[0].active = 1;
        if (rows[r].hit) {
            want.game.collision_debris = 0;
        }
        EXPECT_TRUE(
            coll_is(rows[r].id, rows[r].range, 1100, rows[r].hit ? 0 : 1, rows[r].hit ? 2 : 0));
        END();
    }
}

// CT-5: the walk: each debris' activity, the last counted hit; debris_max's index not read; the
// first hit ends the walk.
UTEST(move, CT_5_walk)
{
    begin();
    coll_base();
    coll_debris(0, 4000);
    coll_debris(1, 4600);
    coll_debris(2, 50);
    want_now();
    want.dgroup.debris[0].active = 1;
    want.dgroup.debris[1].active = 0;
    want.dgroup.debris[2].active = 1;
    want.game.collision_debris = 2;
    EXPECT_TRUE(coll_is("CT-5 a", 140, 1100, 0, 2));
    END();

    begin();
    coll_base();
    coll_debris(2, 4100);
    coll_debris(3, 0);
    want_now();
    want.dgroup.debris[2].active = 1;
    EXPECT_TRUE(coll_is("CT-5 b", 140, 1100, 1, 0));
    EXPECT_EQ(N(7), N(tw.dgroup.debris[3].active));
    END();

    begin();
    coll_base();
    coll_debris(1, 50);
    coll_debris(2, 50);
    want_now();
    want.dgroup.debris[1].active = 1;
    want.game.collision_debris = 1;
    EXPECT_TRUE(coll_is("CT-5 c", 140, 1100, 0, 2));
    EXPECT_EQ(N(7), N(tw.dgroup.debris[2].active));
    END();
}

// CT-6: the planets' walk: the last counted docks; one past the count does not.
UTEST(move, CT_6_planets)
{
    begin();
    coll_base();
    tw.dgroup.planets[1].pos = pos6(0, 0, 4, 5, 2, 3);
    want_now();
    EXPECT_TRUE(coll_is("CT-6 a", 140, 1100, 0, 3));
    END();

    begin();
    coll_base();
    tw.dgroup.planets[2].pos = pos6(0, 0, 4, 5, 2, 3);
    want_now();
    EXPECT_TRUE(coll_is("CT-6 b", 140, 1100, 1, 0));
    END();
}

// CT-7: a later finding overrides an earlier one.
UTEST(move, CT_7_override)
{
    begin();
    coll_base();
    coll_enemy(10);
    coll_debris(0, 20);
    want_now();
    want.dgroup.debris[0].active = 1;
    want.game.collision_debris = 0;
    EXPECT_TRUE(coll_is("CT-7 a", 140, 1100, 0, 2));
    END();

    begin();
    coll_base();
    coll_enemy(10);
    coll_debris(0, 20);
    tw.dgroup.planets[0].pos = pos6(0, 0, 4, 5, 2, 3);
    want_now();
    want.dgroup.debris[0].active = 1;
    want.game.collision_debris = 0;
    EXPECT_TRUE(coll_is("CT-7 b", 140, 1100, 0, 3));
    END();
}

// CT-8: all 12 debris walked, the last one's activity set, no fatal.
UTEST(move, CT_8_twelve)
{
    begin();
    coll_base();
    tw.dgroup.debris_max = 12;
    for (int i = 0; i < 12; i++) {
        coll_debris(i, 4000 + 10 * i);
    }
    want_now();
    for (int i = 0; i < 12; i++) {
        want.dgroup.debris[i].active = 1;
    }
    EXPECT_TRUE(coll_is("CT-8", 140, 1100, 1, 0));
    EXPECT_EQ(N(1), N(tw.dgroup.debris[11].active));
    END();
}

// [DR-1.0.1 #171] CT-9: the conditions the audit's survivors drop or move. (a) The enemy in
// another system square on x alone, cells and x, y equal (DROP-a8af916d; CT-2 f has y); (b) the
// enemy two cells away on y alone (DROP-3252592b; CT-2 d has x): no collision. (c) A debris in
// another cell on x alone (DROP-8b901492; CT-3 has y): skipped, active kept. (d) The debris range
// on y: (0, 139) hits, (0, 140) does not (OFF-81066387, OFF-fced705e: CT-3 and CT-4 put every
// debris at y 0). (e) A planet 64 cells off on x: dist_approx 64 / 2 = 32, not below 32, no
// docking with the margin 0; 63 docks (CONST-ec753321, margin 1, docks at 64).
UTEST(move, CT_9_one_axis)
{
    begin();
    coll_base();
    coll_enemy(0);
    tw.dgroup.enemy_obj.pos.sys_x = 3;
    want_now();
    EXPECT_TRUE(coll_is("CT-9 a", 140, 1100, 1, 0));
    coll_base();
    coll_enemy(0);
    tw.dgroup.enemy_obj.pos.cell_y = 7;
    want_now();
    EXPECT_TRUE(coll_is("CT-9 b", 140, 1100, 1, 0));
    END();

    begin();
    coll_base();
    SPACE_OBJECT *o = coll_debris(0, 100);
    o->pos.cell_x = 5;
    want_now();
    EXPECT_TRUE(coll_is("CT-9 c", 140, 1100, 1, 0));
    END();

    struct {
        const char *id;
        int32_t y;
        bool hit;
    } rows[] = {{"CT-9 d 139", 139, true}, {"CT-9 d 140", 140, false}};
    for (size_t r = 0; r < sizeof rows / sizeof rows[0]; r++) {
        begin();
        coll_base();
        o = coll_debris(0, 0);
        o->pos.y = rows[r].y;
        want_now();
        want.dgroup.debris[0].active = 1;
        if (rows[r].hit) {
            want.game.collision_debris = 0;
        }
        EXPECT_TRUE(coll_is(rows[r].id, 140, 1100, rows[r].hit ? 0 : 1, rows[r].hit ? 2 : 0));
        END();
    }

    struct {
        const char *id;
        int32_t cell_x;
        bool docks;
    } planets[] = {{"CT-9 e 64", 4 + 64, false}, {"CT-9 e 63", 4 + 63, true}};
    for (size_t r = 0; r < sizeof planets / sizeof planets[0]; r++) {
        begin();
        coll_base();
        tw.dgroup.planets[1].pos = pos6(0, 0, planets[r].cell_x, 5, 2, 3);
        want_now();
        EXPECT_TRUE(
            coll_is(planets[r].id, 140, 1100, planets[r].docks ? 0 : 1, planets[r].docks ? 3 : 0));
        END();
    }
}

// ------------------------------------------------------------------------- ship_leave_planet

// tw: planet 2 at sys (1068, -704), cells (0, cell_y); the ship at (5, 6, 7, 8, 1, 2), speed 3,
// heading, mode 4, route_legs 2.
static void leave_base(int16_t heading, int32_t planet_cell_y)
{
    tw.dgroup.planets[2].pos = pos6(9, 9, 0, planet_cell_y, 1068, -704);
    SPACE_OBJECT *ship = &tw.dgroup.ship_obj;
    ship->pos = pos6(5, 6, 7, 8, 1, 2);
    ship->speed = 3;
    ship->heading = heading;
    ship->spelljamming = 4;
    ship->size = 33;
    tw.dgroup.route_legs = 2;
    tw.dgroup.route_leg = 1;
}

// ship_leave_planet(2, scale, extra): the ship at cells (cx, cy) of the planet's square, x, y 0,
// heading kept, stopped, mode 0, route_legs 0; nothing else.
static bool leave_is(const char *id, int16_t heading, int32_t planet_cell_y, int32_t scale,
                     int32_t extra, int32_t cx, int32_t cy)
{
    leave_base(heading, planet_cell_y);
    want_now();
    want.dgroup.ship_obj.pos = pos6(0, 0, cx, cy, 1068, -704);
    want.dgroup.ship_obj.speed = 0;
    want.dgroup.ship_obj.spelljamming = 0;
    want.dgroup.route_legs = 0;
    ship_leave_planet(&tw, 2, scale, extra);
    bool ok = world_is(id);
    if (!ok) {
        pos_is(id, &tw.dgroup.ship_obj.pos, want.dgroup.ship_obj.pos);
    }
    return ok;
}

#define LEAVE_IS(id, heading, planet_cell_y, scale, extra, cx, cy)                                 \
    EXPECT_TRUE(leave_is(id, heading, planet_cell_y, scale, extra, cx, cy))

// LP-1: heading 0: out the back (heading + 200h), 72 cells; (2, 1) the same.
UTEST(move, LP_1_heading_0)
{
    begin();
    LEAVE_IS("LP-1 a", 0, 0, 2, 0, 0, -72);
    LEAVE_IS("LP-1 b", 0, 0, 2, 1, 0, -72);
    END();
}

// LP-2: heading 200h.
UTEST(move, LP_2_heading_200)
{
    begin();
    LEAVE_IS("LP-2", 0x200, 0, 2, 0, 0, 72);
    END();
}

// LP-3: heading 38h: limit 64 against 65.
UTEST(move, LP_3_limit)
{
    begin();
    LEAVE_IS("LP-3 a", 0x38, 0, 2, 0, -25, -60);
    LEAVE_IS("LP-3 b", 0x38, 0, 2, 1, -30, -72);
    END();
}

// LP-4: heading 56h: one ship_at_planet that still holds, limit 65.
UTEST(move, LP_4_second_test)
{
    begin();
    LEAVE_IS("LP-4", 0x56, 0, 2, 0, -42, -66);
    END();
}

// LP-5: heading 80h.
UTEST(move, LP_5_heading_80)
{
    begin();
    LEAVE_IS("LP-5", 0x80, 0, 2, 0, -54, -54);
    END();
}

// LP-6: the planet's cells (0, -80): seven tests, limit 70.
UTEST(move, LP_6_planet_cells)
{
    begin();
    LEAVE_IS("LP-6", 0, -80, 2, 0, 0, -144);
    END();
}

// [DR-1.0.1 #171] LP-7: the turn is the exact (heading + 200h) & 3FFh (TA-1.0.1.6 §4.6). A step
// at speed 12 in mode 1 moves the cells by 12 x fix_sin and 12 x fix_cos of that heading, SAR 12
// (space_object_move); the first odd heading below 200h whose step differs from the even heading
// one below it leaves on another line: the cells differ (the audit's MASK-f46deab9 masks with
// 7FEh, dropping bit 0, and leaves both on the even one's); the heading comes back as it was.
static int32_t lp7_floor12(int32_t v) { return v >= 0 ? v / 4096 : -((-v + 4095) / 4096); }

static bool lp7_steps_differ(int16_t h)
{
    int16_t a = (int16_t)((h + 0x200) & 0x3FF);
    int16_t b = (int16_t)((h - 1 + 0x200) & 0x3FF);
    return lp7_floor12(12 * (int32_t)fix_sin(a)) != lp7_floor12(12 * (int32_t)fix_sin(b)) ||
           lp7_floor12(12 * (int32_t)fix_cos(a)) != lp7_floor12(12 * (int32_t)fix_cos(b));
}

UTEST(move, LP_7_odd_heading)
{
    begin();
    int16_t odd = -1;
    for (int16_t h = 1; h < 0x200 && odd < 0; h = (int16_t)(h + 2)) {
        if (lp7_steps_differ(h)) {
            odd = h;
        }
    }
    ASSERT_GT(N(odd), N(0));
    SPACE_POS last[2];
    const int16_t headings[2] = {odd, (int16_t)(odd - 1)};
    for (int i = 0; i < 2; i++) {
        leave_base(headings[i], 0);
        ship_leave_planet(&tw, 2, 2, 0);
        last[i] = tw.dgroup.ship_obj.pos;
        EXPECT_EQ(N(headings[i]), N(tw.dgroup.ship_obj.heading));
    }
    EXPECT_TRUE(last[0].cell_x != last[1].cell_x || last[0].cell_y != last[1].cell_y);
    END();
}

// ------------------------------------------------------------------------- helm_idle

// HI-1: helm_frame the 32-bit frame count, turn_rate 1, nothing else.
UTEST(move, HI_1_idle)
{
    begin();
    tw.dgroup.frame_count = 0x89ABCDEFu;
    tw.game.helm_frame = 0;
    ts.turn_rate = 9;
    ts.nav_planet = 3;
    want_now();
    want.game.helm_frame = 0x89ABCDEFu;
    Sf3SceneState s_want;
    memcpy(&s_want, &ts, sizeof s_want);
    s_want.turn_rate = 1;
    helm_idle(&tw, &ts);
    WORLD_IS("HI-1");
    EXPECT_EQ(0, memcmp(&s_want, &ts, sizeof ts));
    END();
}

#else

// --------------------------------------------------- suite move_exit: one process for each case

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

// planet_orbit_steps_due on planet with unit and period, the clock a day on.
static void due_exit(const char *id, int16_t planet, int16_t unit, int16_t period)
{
    exit_begin();
    if (planet >= 0 && planet < 8) {
        tw.dgroup.planets[planet].period_unit = unit;
        tw.dgroup.planets[planet].period = period;
    }
    tw.dgroup.day = 1;
    mark(id);
    planet_orbit_steps_due(&tw, planet);
    fatal_returned();
}

// X-1: a period of 0: the original's error_exit(3FCh).
UTEST(move_exit, X_1_period_0)
{
    (void)utest_result;
    due_exit("X-1", 7, 1, 0);
}

// X-2: a unit of 0.
UTEST(move_exit, X_2_unit_0)
{
    (void)utest_result;
    due_exit("X-2", 7, 0, 5);
}

// X-3: a unit of 4.
UTEST(move_exit, X_3_unit_4)
{
    (void)utest_result;
    due_exit("X-3", 7, 4, 5);
}

// X-4: planet -1.
UTEST(move_exit, X_4_due_planet_minus_1)
{
    (void)utest_result;
    due_exit("X-4", -1, 1, 5);
}

// X-5: planet 8.
UTEST(move_exit, X_5_due_planet_8)
{
    (void)utest_result;
    due_exit("X-5", 8, 1, 5);
}

// X-6: planet_orbit_advance on planet 8.
UTEST(move_exit, X_6_advance_planet_8)
{
    (void)utest_result;
    exit_begin();
    mark("X-6");
    planet_orbit_advance(&tw, 8, 1);
    fatal_returned();
}

// X-7: ship_at_planet with divisor 0 in the planet's square.
UTEST(move_exit, X_7_at_divisor_0)
{
    (void)utest_result;
    exit_begin();
    tw.dgroup.planets[3].pos = pos6(0, 0, 0, 0, 10, 20);
    tw.dgroup.ship_obj.pos = pos6(0, 0, 5, 5, 10, 20);
    mark("X-7");
    ship_at_planet(&tw, 3, 0, 0);
    fatal_returned();
}

// X-8: ship_at_planet on planet 8.
UTEST(move_exit, X_8_at_planet_8)
{
    (void)utest_result;
    exit_begin();
    mark("X-8");
    ship_at_planet(&tw, 8, 2, 0);
    fatal_returned();
}

// X-9: planet_in_jam_path on planet 8.
UTEST(move_exit, X_9_jam_planet_8)
{
    (void)utest_result;
    exit_begin();
    mark("X-9");
    planet_in_jam_path(&tw, 8);
    fatal_returned();
}

// X-10: ship_leave_planet on planet 8.
UTEST(move_exit, X_10_leave_planet_8)
{
    (void)utest_result;
    exit_begin();
    mark("X-10");
    ship_leave_planet(&tw, 8, 2, 0);
    fatal_returned();
}

// X-11: ship_collision_test with debris_max 13 and no hit walks past the 12.
UTEST(move_exit, X_11_debris_13)
{
    (void)utest_result;
    exit_begin();
    tw.dgroup.debris_max = 13;
    mark("X-11");
    ship_collision_test(&tw, 140, 1100);
    fatal_returned();
}

// X-12: ship_collision_test with planet_count 9 and no hit reaches ship_at_planet(8).
UTEST(move_exit, X_12_planets_9)
{
    (void)utest_result;
    exit_begin();
    tw.dgroup.planet_count = 9;
    for (int i = 0; i < 8; i++) {
        tw.dgroup.planets[i].pos.sys_x = 50;
    }
    mark("X-12");
    ship_collision_test(&tw, 140, 1100);
    fatal_returned();
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_space_move: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
