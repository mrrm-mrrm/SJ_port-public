// [DR-1.0.1 #150] game/space: the clock and the air (TA-1.0.1.6 §4.3, §4.6, AD-1, AD-3, AD-4, AD-6,
// AD-8; GD-1.0.1 RL-1, RL-4, §13 "Travel, time and air"; IP-1.0.1.6 §1; coding plan CP_150 D-1 to
// D-5): clock_set_rate, game_clock_tick, air_replenish and air_daily_update, with the two tables
// only clock_set_rate reads (TA-1.0.1.6 §4.2). SJ_decomp src/sf3/CODE_0BC5.c, CODE_0FC6.c;
// docs/game/sf3-combat.md "Flight modes and the clock", "Air"; docs/game/sf3-travel.md "Timing".
#include "game/space/space.h"

#include "engine/proc/proc.h"
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"

#include <stdint.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// The tables, each under its original name with its DGROUP offset and src/sf3's values (CP_150
// C-2): a mode's steps per clock advance and the seconds each advance adds.
static const int16_t g_clock_rate_steps[5] = {0x13, 0x17, 0x13, 1, 1}; /* 0794 */
_Static_assert(sizeof g_clock_rate_steps / sizeof g_clock_rate_steps[0] == 5, "0794");
static const int32_t g_clock_rate_seconds[5] = {1, 1, 0xD, 0x10E, 0xCA8}; /* 079E */
_Static_assert(sizeof g_clock_rate_seconds / sizeof g_clock_rate_seconds[0] == 5, "079E");

// The original's constants: the flight modes, the clock's limits (each tested by >: GD:RL-1), a
// year's days in the day numbers, the air a ton holds for one crew member, the air's qualities.
enum {
    CLOCK_MODES = 5,
    CLOCK_SECOND_LAST = 60,
    CLOCK_MINUTE_LAST = 60,
    CLOCK_HOUR_LAST = 24,
    CLOCK_DAY_LAST = 365,
    CLOCK_YEAR_DAYS = 365,
    AIR_PER_TON = 106
};
enum { AIR_GOOD = 0, AIR_FOULED = 1, AIR_DEADLY = 2, AIR_NONE = 3 };

// The 16- and 32-bit wraps the original's registers make, without an implementation-defined
// conversion (CODE_GUIDELINE; as records_s16).
static int16_t clock_s16(uint16_t v)
{
    return v < 0x8000u ? (int16_t)v : (int16_t)((int32_t)v - 0x10000);
}

static int32_t clock_s32(uint32_t v) { return v < 0x80000000u ? (int32_t)v : -(int32_t)~v - 1; }

// TA-1.0.1.6 §4.6 (a rule function on w; CP_150 C-2, D-2). GD:RL-4 (AD-8): a mode outside 0-4,
// which no caller passes, is FATAL_PORT where the original read past the tables. Original: SF3
// clock_set_rate (CODE_0BC5:2ED5)
void clock_set_rate(World *w, int16_t mode)
{
    SJ_TRACE_FN();
    if (mode < 0 || mode >= CLOCK_MODES) {
        proc_fatal(FATAL_PORT, 0, "clock_set_rate");
    }
    w->dgroup.clock_steps = g_clock_rate_steps[mode];
    w->dgroup.clock_seconds = g_clock_rate_seconds[mode];
}

// TA-1.0.1.6 §4.3, AD-6 (CP_150 C-1, D-3): the original's carries on g_world, the second compared
// as the signed long it is, the minute, hour, day and year wrapping at 16 bits; CALENDAR_MINUTE
// runs once per carry, in place of the original's air_daily_update(). GD:RL-4 (AD-8 (b)):
// clock_steps 0, the original's divide error, is FATAL_PORT before the division. Original: SF3
// game_clock_tick (CODE_0FC6:165D)
void game_clock_tick(void)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &g_world.dgroup;
    d->frame_count++;
    if (d->clock_steps == 0) {
        proc_fatal(FATAL_PORT, 0, "game_clock_tick");
    }
    if (d->frame_count % (uint32_t)d->clock_steps != 0) {
        return;
    }
    d->second = clock_s32((uint32_t)d->second + (uint32_t)d->clock_seconds);
    while (d->second > CLOCK_SECOND_LAST) {
        d->second -= CLOCK_SECOND_LAST;
        d->minute = clock_s16((uint16_t)(d->minute + 1));
        if (d->minute > CLOCK_MINUTE_LAST) {
            d->minute = 0;
            d->hour = clock_s16((uint16_t)(d->hour + 1));
            if (d->hour > CLOCK_HOUR_LAST) {
                d->hour = 0;
                d->day = clock_s16((uint16_t)(d->day + 1));
                if (d->day > CLOCK_DAY_LAST) {
                    d->day = 0;
                    d->year = clock_s16((uint16_t)(d->year + 1));
                }
            }
        }
        // In place of the original's air_daily_update() (TA-1.0.1.6 §4.3).
        tick_calendar_run(CALENDAR_MINUTE);
    }
}

// TA-1.0.1.6 §4.6 (a rule function on w and party; CP_150 C-3, D-4): AD-3: a nonzero ship.party
// (either word) stands for the party, whose crew_alive is party's. The product is 16-bit and the
// division signed and truncating; -8000h / -1 wraps (CP_150 R-4). A ship without a party keeps the
// original's quirk, its crew (or 1) stored; GD:RL-4 (AD-8 (b)): its crew 0, the original's divide
// error, is FATAL_PORT before the division. Original: SF3 air_replenish (CODE_0BC5:2872)
void air_replenish(World *w, PARTY *party)
{
    SJ_TRACE_FN();
    SHIP *ship = &w->game.ship;
    w->game.air_year = w->dgroup.year;
    w->game.air_day = w->dgroup.day;
    ship->air_quality = AIR_GOOD;
    int16_t product = clock_s16((uint16_t)(ship->tonnage * AIR_PER_TON));
    if (ship->party != 0) {
        int16_t divisor = (int16_t)(party->crew_alive == 0 ? 1 : party->crew_alive);
        ship->air = clock_s16((uint16_t)(product / divisor));
        return;
    }
    if (ship->crew == 0) {
        proc_fatal(FATAL_PORT, 0, "air_replenish");
    }
    ship->air = (int16_t)(product / ship->crew == 0 ? 1 : ship->crew);
}

// TA-1.0.1.6 §4.3, §4.6, AD-6 (CALENDAR_MINUTE's update; CP_150 C-4, D-5): the day numbers are
// 16-bit, so day 365 and the next year's day 0 are one day (GD:RL-1); a refill passes g_world and
// g_party on. Original: SF3 air_daily_update (CODE_0BC5:291E)
void air_daily_update(void)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &g_world.dgroup;
    SF3_GAME *game = &g_world.game;
    SHIP *ship = &game->ship;
    uint16_t then = (uint16_t)(game->air_year * CLOCK_YEAR_DAYS + game->air_day);
    uint16_t now = (uint16_t)(d->year * CLOCK_YEAR_DAYS + d->day);
    if (now == then) {
        return;
    }
    game->air_year = d->year;
    game->air_day = d->day;
    ship->air = clock_s16((uint16_t)((uint16_t)ship->air - (uint16_t)(now - then)));
    if (ship->air >= 1) {
        return;
    }
    if (ship->air_quality == AIR_GOOD) {
        air_replenish(&g_world, &g_party);
        ship->air_quality = AIR_FOULED;
        d->air_message = AIR_FOULED;
    } else if (ship->air_quality == AIR_FOULED) {
        air_replenish(&g_world, &g_party);
        ship->air_quality = AIR_DEADLY;
        d->air_message = AIR_DEADLY;
    } else if (ship->air_quality == AIR_DEADLY) {
        ship->air = 0;
        ship->air_quality = AIR_NONE;
        d->air_message = AIR_NONE;
    }
}
