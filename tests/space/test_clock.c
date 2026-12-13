// [DR-1.0.1 #150] space.clock (TA-1.0.1.6 §4.3, §4.6, §8, AD-3, AD-6, AD-8; GD-1.0.1 RL-1, RL-4,
// §13 "Travel, time and air"; coding plan CP_150 §4): game/space's clock and air, clock_set_rate,
// game_clock_tick, air_replenish and air_daily_update (SJ_decomp src/sf3/CODE_0BC5.c,
// CODE_0FC6.c; docs/game/sf3-combat.md "Flight modes and the clock", "Air"; docs/game/sf3-travel.md
// "Timing", "Quirks"). No files, no time.
//
// Every case starts from the program image (begin): the calendar's lists empty, g_world, g_party
// and g_sf3 at theirs ([maintenance #389] no hook). A recorder subscribed to CALENDAR_MINUTE logs
// the clock each run sees. tw and tp are a World and a PARTY apart from g_world and g_party, for
// the rule functions' parameters.
//
// Built a second time with SPACE_CLOCK_EXITS as test_space_clock_exits, whose clock_exit cases end
// the process; CTest runs each through tests/app/expect_exit.cmake. Each case writes its marker
// "<ID> ok" to stderr before its fatal call, and "returned" and exit 99 after it. main refuses to
// run without SDL's dummy video driver, which keeps every fatal's box on stderr.
//
// [DR-1.0.1 #153] travel_day_update is ported and leaves no name (coding plan CP_153 D-7): TK-9 (b)
// reads that CALENDAR_DAY did not run by encounter_day, which the real update would set.
//
// [maintenance #389] space_unported and its test hook are gone with the last stub (TA-1.0.1.6 §4.8,
// §4.9; coding plan CP_389 D-2): the hook, its log or count and the checks that read it go. The
// paragraphs above that name the hook or a stub describe the file before #389.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "engine/proc/proc.h"
#include "engine/tick/tick.h"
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

// AD-3's far pointer of the party, as game_new stores it.
#define PARTY_FAR 0x36E28B43u

// ------------------------------------------------------------------------- the logs, the start

enum { REC_MAX = 64 };

static World tw;
static PARTY tp;

// The program image of every state the functions touch, tw and tp zero. [maintenance #389]
static void begin(void)
{
    tick_reset();
    world_reset();
    shared_reset();
    space_reset();
    memset(&tw, 0, sizeof tw);
    memset(&tp, 0, sizeof tp);
}

#ifndef SPACE_CLOCK_EXITS

// ------------------------------------------------------------------- the recorder, the clock

// The clock one CALENDAR_MINUTE run saw.
typedef struct MinuteSeen {
    int32_t second;
    int16_t minute, hour, day, year;
} MinuteSeen;

static MinuteSeen rec[REC_MAX];
static size_t rec_n;

// The recorder: each run's clock (runs past the capacity only counted).
static void minute_rec(void)
{
    if (rec_n < REC_MAX) {
        const WorldDgroup *d = &g_world.dgroup;
        MinuteSeen s = {d->second, d->minute, d->hour, d->day, d->year};
        rec[rec_n] = s;
    }
    rec_n++;
}

// begin with the recorder subscribed and the rate (steps, seconds).
static void begin_rec(int16_t steps, int32_t seconds)
{
    begin();
    rec_n = 0;
    tick_calendar_subscribe(CALENDAR_MINUTE, minute_rec);
    g_world.dgroup.clock_steps = steps;
    g_world.dgroup.clock_seconds = seconds;
}

// g_world's clock.
static void clock_at(int32_t second, int16_t minute, int16_t hour, int16_t day, int16_t year)
{
    WorldDgroup *d = &g_world.dgroup;
    d->second = second;
    d->minute = minute;
    d->hour = hour;
    d->day = day;
    d->year = year;
}

// ---------------------------------------------------------------------- CR: clock_set_rate

// CR-1: modes 0-4 on tw: the tables' rates, mode 4 last; g_world unchanged.
UTEST(clock, CR_1_rates)
{
    begin();
    g_world.dgroup.clock_steps = 0x5A5A;
    g_world.dgroup.clock_seconds = 0x5A5A5A5A;
    static const int16_t steps[5] = {19, 23, 19, 1, 1};
    static const int32_t seconds[5] = {1, 1, 13, 270, 3240};
    for (int16_t m = 0; m < 5; m++) {
        tw.dgroup.clock_steps = -7;
        tw.dgroup.clock_seconds = -7;
        clock_set_rate(&tw, m);
        EXPECT_EQ(N(steps[m]), N(tw.dgroup.clock_steps));
        EXPECT_EQ(N(seconds[m]), N(tw.dgroup.clock_seconds));
    }
    EXPECT_EQ(N(1), N(tw.dgroup.clock_steps));
    EXPECT_EQ(N(3240), N(tw.dgroup.clock_seconds));
    EXPECT_EQ(N(0x5A5A), N(g_world.dgroup.clock_steps));
    EXPECT_EQ(N(0x5A5A5A5A), N(g_world.dgroup.clock_seconds));
}

// ---------------------------------------------------------------------- TK: game_clock_tick

// TK-1: every 19th frame adds the seconds: 18 nothing, 19 one, 20 nothing.
UTEST(clock, TK_1_steps)
{
    begin_rec(19, 1);
    g_world.dgroup.frame_count = 17;
    clock_at(5, 0, 0, 0, 0);
    game_clock_tick();
    EXPECT_EQ(N(18), N(g_world.dgroup.frame_count));
    EXPECT_EQ(N(5), N(g_world.dgroup.second));
    game_clock_tick();
    EXPECT_EQ(N(19), N(g_world.dgroup.frame_count));
    EXPECT_EQ(N(6), N(g_world.dgroup.second));
    game_clock_tick();
    EXPECT_EQ(N(20), N(g_world.dgroup.frame_count));
    EXPECT_EQ(N(6), N(g_world.dgroup.second));
    EXPECT_EQ(N(0), N(rec_n));
}

// TK-2: the count wraps at 32 bits: FFFFFFFFh + 1 is 0, a multiple of 19 (2^32 mod 19 is 6, so a
// wider count would add nothing).
UTEST(clock, TK_2_count_wraps)
{
    begin_rec(19, 1);
    g_world.dgroup.frame_count = 0xFFFFFFFFu;
    clock_at(5, 0, 0, 0, 0);
    game_clock_tick();
    EXPECT_EQ(N(0), N(g_world.dgroup.frame_count));
    EXPECT_EQ(N(6), N(g_world.dgroup.second));
}

// TK-3: the second carries above 60: 59 + 1 is 60, no run; 60 + 1 carries, one run.
UTEST(clock, TK_3_second_limit)
{
    begin_rec(1, 1);
    clock_at(59, 10, 0, 0, 0);
    game_clock_tick();
    EXPECT_EQ(N(60), N(g_world.dgroup.second));
    EXPECT_EQ(N(10), N(g_world.dgroup.minute));
    EXPECT_EQ(N(0), N(rec_n));
    game_clock_tick();
    EXPECT_EQ(N(1), N(g_world.dgroup.second));
    EXPECT_EQ(N(11), N(g_world.dgroup.minute));
    ASSERT_EQ(N(1), N(rec_n));
    EXPECT_EQ(N(1), N(rec[0].second));
    EXPECT_EQ(N(11), N(rec[0].minute));
}

// TK-4: the minute carries above 60: 59 to 60, the hour kept; 60 to 0, the hour + 1.
UTEST(clock, TK_4_minute_limit)
{
    begin_rec(1, 1);
    clock_at(60, 59, 3, 0, 0);
    game_clock_tick();
    EXPECT_EQ(N(60), N(g_world.dgroup.minute));
    EXPECT_EQ(N(3), N(g_world.dgroup.hour));
    g_world.dgroup.second = 60;
    game_clock_tick();
    EXPECT_EQ(N(0), N(g_world.dgroup.minute));
    EXPECT_EQ(N(4), N(g_world.dgroup.hour));
    EXPECT_EQ(N(2), N(rec_n));
}

// TK-5: the hour carries above 24: 23 to 24, the day kept; 24 to 0, the day + 1.
UTEST(clock, TK_5_hour_limit)
{
    begin_rec(1, 1);
    clock_at(60, 60, 23, 9, 0);
    game_clock_tick();
    EXPECT_EQ(N(0), N(g_world.dgroup.minute));
    EXPECT_EQ(N(24), N(g_world.dgroup.hour));
    EXPECT_EQ(N(9), N(g_world.dgroup.day));
    clock_at(60, 60, 24, 9, 0);
    game_clock_tick();
    EXPECT_EQ(N(0), N(g_world.dgroup.hour));
    EXPECT_EQ(N(10), N(g_world.dgroup.day));
}

// TK-6: the day carries above 365: 364 to 365, the year kept; 365 to 0, the year + 1.
UTEST(clock, TK_6_day_limit)
{
    begin_rec(1, 1);
    clock_at(60, 60, 24, 364, 2);
    game_clock_tick();
    EXPECT_EQ(N(0), N(g_world.dgroup.hour));
    EXPECT_EQ(N(365), N(g_world.dgroup.day));
    EXPECT_EQ(N(2), N(g_world.dgroup.year));
    clock_at(60, 60, 24, 365, 2);
    game_clock_tick();
    EXPECT_EQ(N(0), N(g_world.dgroup.day));
    EXPECT_EQ(N(3), N(g_world.dgroup.year));
}

// TK-7: mode 4's 3240 seconds: (a) from 0, 53 runs to 60 (not above it); (b) from 1 at 5:30, 54
// runs, each seeing its own clock, the 31st the hour's carry, the last 1 at 6:23.
UTEST(clock, TK_7_minute_runs)
{
    begin_rec(0, 0);
    clock_set_rate(&g_world, 4);
    clock_at(0, 0, 0, 0, 0);
    game_clock_tick();
    ASSERT_EQ(N(53), N(rec_n));
    EXPECT_EQ(N(60), N(rec[52].second));
    EXPECT_EQ(N(53), N(rec[52].minute));
    EXPECT_EQ(N(60), N(g_world.dgroup.second));
    EXPECT_EQ(N(53), N(g_world.dgroup.minute));
    EXPECT_EQ(N(0), N(g_world.dgroup.hour));

    rec_n = 0;
    clock_at(1, 30, 5, 0, 0);
    game_clock_tick();
    ASSERT_EQ(N(54), N(rec_n));
    for (size_t i = 0; i < 54; i++) {
        EXPECT_EQ(N(3241 - 60 * (long long)(i + 1)), N(rec[i].second));
    }
    EXPECT_EQ(N(3181), N(rec[0].second));
    EXPECT_EQ(N(31), N(rec[0].minute));
    EXPECT_EQ(N(5), N(rec[0].hour));
    EXPECT_EQ(N(1381), N(rec[30].second));
    EXPECT_EQ(N(0), N(rec[30].minute));
    EXPECT_EQ(N(6), N(rec[30].hour));
    EXPECT_EQ(N(1), N(rec[53].second));
    EXPECT_EQ(N(23), N(rec[53].minute));
    EXPECT_EQ(N(6), N(rec[53].hour));
    EXPECT_EQ(N(1), N(g_world.dgroup.second));
    EXPECT_EQ(N(23), N(g_world.dgroup.minute));
    EXPECT_EQ(N(6), N(g_world.dgroup.hour));
}

// TK-8: every limit at once: one run, which sees the whole carry.
UTEST(clock, TK_8_full_carry)
{
    begin_rec(1, 1);
    clock_at(60, 60, 24, 365, 7);
    game_clock_tick();
    ASSERT_EQ(N(1), N(rec_n));
    EXPECT_EQ(N(1), N(rec[0].second));
    EXPECT_EQ(N(0), N(rec[0].minute));
    EXPECT_EQ(N(0), N(rec[0].hour));
    EXPECT_EQ(N(0), N(rec[0].day));
    EXPECT_EQ(N(8), N(rec[0].year));
}

// The air of TK-9 and the AD rows: g_world's ship, tonnage 40, AD-3's party, quality good, air 50,
// message 9; g_party's crew_alive 20 (a refill 40 x 106 / 20 = 212).
static void air_set(void)
{
    SHIP *ship = &g_world.game.ship;
    ship->tonnage = 40;
    ship->party = PARTY_FAR;
    ship->air_quality = 0;
    ship->air = 50;
    g_world.dgroup.air_message = 9;
    g_party.crew_alive = 20;
}

// TK-9: SF3's subscriptions (no recorder): (a) a tick without carry leaves the air; (b) a day carry
// runs air_daily_update through the list, not CALENDAR_DAY's travel_day_update; (c) with the lists
// emptied, nothing reaches it: game_clock_tick does not call it.
UTEST(clock, TK_9_list_runs)
{
    begin();
    space_calendar_init();
    air_set();
    g_world.dgroup.clock_steps = 1;
    g_world.dgroup.clock_seconds = 1;
    g_world.game.ship.air = 10;
    g_world.game.air_day = 3;
    clock_at(5, 0, 0, 3, 0);
    game_clock_tick();
    EXPECT_EQ(N(10), N(g_world.game.ship.air));
    EXPECT_EQ(N(3), N(g_world.game.air_day));

    clock_at(60, 60, 24, 3, 0);
    game_clock_tick();
    EXPECT_EQ(N(4), N(g_world.dgroup.day));
    EXPECT_EQ(N(9), N(g_world.game.ship.air));
    EXPECT_EQ(N(4), N(g_world.game.air_day));
    // [DR-1.0.1 #153] CALENDAR_DAY not run: the real travel_day_update would set encounter_day to
    // the day, 4 (CP_153 D-7).
    EXPECT_EQ(N(0), N(g_world.game.encounter_day));

    tick_reset();
    g_world.game.ship.air = 10;
    g_world.game.air_day = 3;
    clock_at(60, 60, 24, 3, 0);
    game_clock_tick();
    EXPECT_EQ(N(4), N(g_world.dgroup.day));
    EXPECT_EQ(N(10), N(g_world.game.ship.air));
    EXPECT_EQ(N(3), N(g_world.game.air_day));
}

// TK-10: the 16- and 32-bit wraps: the minute 7FFEh + 1 carries, 7FFFh + 1 is -8000h, which does
// not; the year 7FFFh + 1 is -8000h; the second compared signed: 7FFFFFFFh + 1, 0 - 1 and -100 + 1
// run nothing.
UTEST(clock, TK_10_wraps)
{
    begin_rec(1, 1);
    clock_at(60, 0x7FFE, 3, 0, 0);
    game_clock_tick();
    EXPECT_EQ(N(0), N(g_world.dgroup.minute));
    EXPECT_EQ(N(4), N(g_world.dgroup.hour));
    clock_at(60, 0x7FFF, 3, 0, 0);
    game_clock_tick();
    EXPECT_EQ(N(-0x8000), N(g_world.dgroup.minute));
    EXPECT_EQ(N(3), N(g_world.dgroup.hour));
    clock_at(60, 60, 24, 365, 0x7FFF);
    game_clock_tick();
    EXPECT_EQ(N(-0x8000), N(g_world.dgroup.year));
    EXPECT_EQ(N(0), N(g_world.dgroup.day));
    EXPECT_EQ(N(3), N(rec_n));

    rec_n = 0;
    clock_at(0x7FFFFFFF, 0, 0, 0, 0);
    game_clock_tick();
    EXPECT_EQ(N(-0x7FFFFFFF - 1), N(g_world.dgroup.second));
    g_world.dgroup.clock_seconds = -1;
    clock_at(0, 0, 0, 0, 0);
    game_clock_tick();
    EXPECT_EQ(N(-1), N(g_world.dgroup.second));
    g_world.dgroup.clock_seconds = 1;
    clock_at(-100, 0, 0, 0, 0);
    game_clock_tick();
    EXPECT_EQ(N(-99), N(g_world.dgroup.second));
    EXPECT_EQ(N(0), N(rec_n));
    EXPECT_EQ(N(0), N(g_world.dgroup.minute));
}

// ------------------------------------------------------------------------ AR: air_replenish

// tw's ship (tonnage, party) and its party's crew_alive.
static void tw_ship(int16_t tonnage, uint32_t party, int16_t crew_alive)
{
    tw.game.ship.tonnage = tonnage;
    tw.game.ship.party = party;
    tp.crew_alive = crew_alive;
}

static World world_before;
static PARTY party_before;

// AR-1: on tw and tp: the date, quality good, 40 x 106 / 40; g_world and g_party unchanged.
UTEST(clock, AR_1_parameters)
{
    begin();
    tw.dgroup.year = 3;
    tw.dgroup.day = 200;
    tw.game.ship.air_quality = 2;
    tw.game.ship.air = 0x1111;
    tw_ship(40, PARTY_FAR, 40);
    g_party.crew_alive = 5;
    g_world.game.ship.air = 0x2222;
    memcpy(&world_before, &g_world, sizeof world_before);
    memcpy(&party_before, &g_party, sizeof party_before);
    air_replenish(&tw, &tp);
    EXPECT_EQ(N(106), N(tw.game.ship.air));
    EXPECT_EQ(N(0), N(tw.game.ship.air_quality));
    EXPECT_EQ(N(3), N(tw.game.air_year));
    EXPECT_EQ(N(200), N(tw.game.air_day));
    EXPECT_EQ(0, memcmp(&world_before, &g_world, sizeof world_before));
    EXPECT_EQ(0, memcmp(&party_before, &g_party, sizeof party_before));
}

// AR-2: nobody alive divides by 1: crew_alive 0, 1, 3.
UTEST(clock, AR_2_crew_alive)
{
    begin();
    static const struct {
        int16_t alive, air;
    } rows[3] = {{0, 4240}, {1, 4240}, {3, 1413}};
    for (size_t i = 0; i < 3; i++) {
        tw_ship(40, PARTY_FAR, rows[i].alive);
        tw.game.ship.air = -5;
        air_replenish(&tw, &tp);
        EXPECT_EQ(N(rows[i].air), N(tw.game.ship.air));
    }
}

// AR-3: the party tested by both words: 00000001h, 00010000h; 0 takes the crew branch.
UTEST(clock, AR_3_party_words)
{
    begin();
    tw.game.ship.crew = 30;
    static const struct {
        uint32_t party;
        int16_t air;
    } rows[3] = {{0x00000001u, 106}, {0x00010000u, 106}, {0, 30}};
    for (size_t i = 0; i < 3; i++) {
        tw_ship(40, rows[i].party, 40);
        tw.game.ship.air = -5;
        air_replenish(&tw, &tp);
        EXPECT_EQ(N(rows[i].air), N(tw.game.ship.air));
    }
}

// AR-4: without a party the quirk: the crew stored when tonnage x 106 / crew is nonzero, else 1;
// the date and quality set either way.
UTEST(clock, AR_4_no_party)
{
    begin();
    tw.dgroup.year = 5;
    tw.dgroup.day = 6;
    static const struct {
        int16_t tonnage;
        uint8_t crew;
        int16_t air;
    } rows[4] = {{1, 106, 106}, {1, 107, 1}, {0, 1, 1}, {1, 1, 1}};
    for (size_t i = 0; i < 4; i++) {
        tw_ship(rows[i].tonnage, 0, 40);
        tw.game.ship.crew = rows[i].crew;
        tw.game.ship.air = -5;
        tw.game.ship.air_quality = 3;
        tw.game.air_year = 0;
        tw.game.air_day = 0;
        air_replenish(&tw, &tp);
        EXPECT_EQ(N(rows[i].air), N(tw.game.ship.air));
        EXPECT_EQ(N(0), N(tw.game.ship.air_quality));
        EXPECT_EQ(N(5), N(tw.game.air_year));
        EXPECT_EQ(N(6), N(tw.game.air_day));
    }
}

// AR-5: the product is 16-bit (310 x 106 = 32860 is -32676), the quotient truncated toward zero.
UTEST(clock, AR_5_product_wraps)
{
    begin();
    tw_ship(310, PARTY_FAR, 5);
    air_replenish(&tw, &tp);
    EXPECT_EQ(N(-6535), N(tw.game.ship.air));
}

// --------------------------------------------------------------------- AD: air_daily_update

// air_set, the air's date (air_year, air_day) and the clock's (year, day).
static void ad_begin(int16_t air_year, int16_t air_day, int16_t year, int16_t day)
{
    begin();
    air_set();
    g_world.game.air_year = air_year;
    g_world.game.air_day = air_day;
    g_world.dgroup.year = year;
    g_world.dgroup.day = day;
}

// The ship's air, quality, the message and the air's date.
static bool air_is(int16_t air, uint8_t quality, uint8_t message, int16_t air_year, int16_t air_day)
{
    const SF3_GAME *g = &g_world.game;
    bool ok = g->ship.air == air && g->ship.air_quality == quality &&
              g_world.dgroup.air_message == message && g->air_year == air_year &&
              g->air_day == air_day;
    if (!ok) {
        fprintf(stderr, "air %d quality %u message %u date (%d, %d), want %d %u %u (%d, %d)\n",
                g->ship.air, g->ship.air_quality, g_world.dgroup.air_message, g->air_year,
                g->air_day, air, quality, message, air_year, air_day);
    }
    return ok;
}

// AD-1: the same day: nothing changes.
UTEST(clock, AD_1_same_day)
{
    ad_begin(2, 100, 2, 100);
    air_daily_update();
    EXPECT_TRUE(air_is(50, 0, 9, 2, 100));
}

// AD-2: one day: one less, the date stored.
UTEST(clock, AD_2_one_day)
{
    ad_begin(2, 100, 2, 101);
    air_daily_update();
    EXPECT_TRUE(air_is(49, 0, 9, 2, 101));
}

// AD-3: across a year, 9 days: (a) 50 to 41; (b) 3 to -6, the refill fouled.
UTEST(clock, AD_3_across_year)
{
    ad_begin(2, 360, 3, 4);
    air_daily_update();
    EXPECT_TRUE(air_is(41, 0, 9, 3, 4));
    ad_begin(2, 360, 3, 4);
    g_world.game.ship.air = 3;
    air_daily_update();
    EXPECT_TRUE(air_is(212, 1, 1, 3, 4));
}

// AD-4: day 365 and the next year's day 0 are the same day number: nothing.
UTEST(clock, AD_4_day_365)
{
    ad_begin(0, 365, 1, 0);
    air_daily_update();
    EXPECT_TRUE(air_is(50, 0, 9, 0, 365));
}

// AD-5: the day numbers are 16-bit: 179 x 365 + 201 = 65536 is day 0: nothing, the date kept.
UTEST(clock, AD_5_day_number_wraps)
{
    ad_begin(0, 0, 179, 201);
    air_daily_update();
    EXPECT_TRUE(air_is(50, 0, 9, 0, 0));
}

// AD-6: a day back: the difference FFFFh, so the air one more, the date stored.
UTEST(clock, AD_6_day_back)
{
    ad_begin(2, 100, 2, 99);
    air_daily_update();
    EXPECT_TRUE(air_is(51, 0, 9, 2, 99));
}

// AD-7: quality good: 2 to 1 is kept; 1 to 0 refills, fouled.
UTEST(clock, AD_7_good)
{
    ad_begin(2, 100, 2, 101);
    g_world.game.ship.air = 2;
    air_daily_update();
    EXPECT_TRUE(air_is(1, 0, 9, 2, 101));
    ad_begin(2, 100, 2, 101);
    g_world.game.ship.air = 1;
    air_daily_update();
    EXPECT_TRUE(air_is(212, 1, 1, 2, 101));
}

// AD-8: the air at 0 by quality: fouled refills, deadly; deadly gives none; none stays, no refill.
UTEST(clock, AD_8_qualities)
{
    ad_begin(2, 100, 2, 101);
    g_world.game.ship.air = 1;
    g_world.game.ship.air_quality = 1;
    air_daily_update();
    EXPECT_TRUE(air_is(212, 2, 2, 2, 101));
    ad_begin(2, 100, 2, 101);
    g_world.game.ship.air = 1;
    g_world.game.ship.air_quality = 2;
    air_daily_update();
    EXPECT_TRUE(air_is(0, 3, 3, 2, 101));
    ad_begin(2, 100, 2, 101);
    g_world.game.ship.air = 0;
    g_world.game.ship.air_quality = 3;
    air_daily_update();
    EXPECT_TRUE(air_is(-1, 3, 9, 2, 101));
}

#else

// ------------------------------------------------- suite clock_exit: one process for each case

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

// X-1: a mode below 0.
UTEST(clock_exit, X_1_mode_negative)
{
    (void)utest_result;
    exit_begin();
    mark("X-1");
    clock_set_rate(&tw, -1);
    fatal_returned();
}

// X-2: a mode past 4.
UTEST(clock_exit, X_2_mode_five)
{
    (void)utest_result;
    exit_begin();
    mark("X-2");
    clock_set_rate(&tw, 5);
    fatal_returned();
}

// X-3: clock_steps 0.
UTEST(clock_exit, X_3_steps_zero)
{
    (void)utest_result;
    exit_begin();
    g_world.dgroup.clock_steps = 0;
    g_world.dgroup.clock_seconds = 1;
    mark("X-3");
    game_clock_tick();
    fatal_returned();
}

// X-4: a ship without a party whose crew is 0.
UTEST(clock_exit, X_4_no_party_no_crew)
{
    (void)utest_result;
    exit_begin();
    tw.game.ship.tonnage = 40;
    tw.game.ship.party = 0;
    tw.game.ship.crew = 0;
    mark("X-4");
    air_replenish(&tw, &tp);
    fatal_returned();
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_space_clock: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
