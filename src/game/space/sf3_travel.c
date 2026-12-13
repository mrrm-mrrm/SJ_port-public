// [DR-1.0.1 #153] game/space: travel by days (TA-1.0.1.6 §4.1, §4.3, §4.6, AD-1, AD-4, AD-6, AD-8;
// GD-1.0.1 RL-1, RL-4, RL-10, §13 "Travel, time and air"; IP-1.0.1.6 §1; coding plan CP_153 D-1 to
// D-4): travel_day_update, asteroid_field_enter and travel_skip_to_destination, with the string
// only asteroid_field_enter reads (TA-1.0.1.6 §4.2). SJ_decomp src/sf3/CODE_04E5.c and SF3's
// disassembly (linear 17DE6-18412) where the decompile is silent; docs/game/sf3-travel.md "Travel
// by days", "Quirks"; docs/game/sf3-combat.md "Flight modes and the clock".
#include "game/space/space.h"
#include "space_internal.h"

#include "engine/proc/proc.h"
#include "engine/text/text.h"
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// The string, under its original name with its DGROUP offset (TA-1.0.1.6 §4.2; CP_153 D-1):
// asteroid_field_enter is its only reader.
SPACE_STRING(str_asteroid_field_ahead, 22, "ASTEROID FIELD AHEAD!"); /* 02DE */

// travel_day_update's rules (CP_153 C-1): the crew whose identify_used the day clears, the planet
// images the walk reads, the chances near a planet, near the sun (below 2200) and elsewhere, the
// difficulty's steps, the mission's bonus and its 15 % roll, the story's stage, its 15 days and
// its certain encounter; Borland's rand range and the rolls' percent.
enum {
    CREW = 10,
    PLANET_IMAGES = 8,
    CHANCE_PLANET = 30,
    CHANCE_SUN = 20,
    CHANCE_WILD = 15,
    SUN_NEAR = 2200,
    DIFFICULTY_EASY = 0,
    DIFFICULTY_HARD = 2,
    DIFFICULTY_STEP = 10,
    MISSION_BONUS = 99,
    MISSION_CHANCE = 15,
    MISSION_FLAG_DONE = 1,
    MISSION_STATE_MET = 1,
    MISSION_STATE_BLOCK = 8,
    MISSION_AT_SYS = -1,
    STORY_STAGE_1 = 1,
    STORY_DAYS = 15,
    STORY_CHANCE = 100,
    PERCENT = 100,
    RAND_RANGE = 0x8000
};

// asteroid_field_enter's (CP_153 C-2): the spawn chance and debris count of a field, its duration
// 5 + 0-14, the warning's colour and the bridge position that reports it, the six spawns and their
// distances (g_hostility_table + A2h = 1388h when not spelljamming; 600 or 2000 + 0-1999 when
// still spelljamming, by a 30 % split), the 12 debris, the 5 % encounter.
enum {
    FIELD_SPAWN_CHANCE = 99,
    FIELD_DEBRIS_MAX = 12,
    FIELD_DURATION_BASE = 5,
    FIELD_DURATION_SPREAD = 15,
    FIELD_COLOR = 4,
    LOOKOUT_POSITION = 5,
    FIELD_SPAWNS = 6,
    FIELD_SPAWN_FAR = 5000,
    FIELD_SPAWN_FAR_SPREAD = 5000,
    FIELD_SPLIT = 30,
    FIELD_SPAWN_NEAR = 600,
    FIELD_SPAWN_MID = 2000,
    FIELD_SPAWN_JAM_SPREAD = 2000,
    FIELD_DEBRIS = 12,
    FIELD_ENCOUNTER = 5
};

// travel_skip_to_destination's (CP_153 C-3): a year's last day, the asteroid roll per day (15 in
// 1000), the cells a stop in a field or combat leaves short, the course's two legs; the jam
// streaks before g_route, the last of which route[-1] starts in (#153 cycle 2).
enum {
    YEAR_LAST_DAY = 365,
    ASTEROID_ROLLS = 1000,
    ASTEROID_CHANCE = 15,
    FIELD_CELLS_SHORT = 100,
    ROUTE_LEGS_MAX = 2,
    JAM_STREAKS = 20
};
_Static_assert(sizeof g_world.dgroup.route / sizeof g_world.dgroup.route[0] == ROUTE_LEGS_MAX,
               "1F90");
_Static_assert(sizeof g_world.dgroup.jam_streaks / sizeof g_world.dgroup.jam_streaks[0] ==
                   JAM_STREAKS,
               "1E68");
_Static_assert(sizeof g_party.crew / sizeof g_party.crew[0] == CREW, "PARTY crew");
_Static_assert(sizeof g_sf3.planet_images / sizeof g_sf3.planet_images[0] == PLANET_IMAGES, "6A6E");
_Static_assert(sizeof g_world.dgroup.debris / sizeof g_world.dgroup.debris[0] == FIELD_DEBRIS,
               "debris");

// The 16- and 32-bit wraps the original's registers make, without an implementation-defined
// conversion (CODE_GUIDELINE; as sf3_frame.c's).
static int16_t travel_s16(uint16_t v)
{
    return v < 0x8000u ? (int16_t)v : (int16_t)((int32_t)v - 0x10000);
}

static int32_t travel_s32(uint32_t v) { return v < 0x80000000u ? (int32_t)v : -(int32_t)~v - 1; }

// A roll of 0 to k - 1 from a draw: (int16)(r * k / 8000h), the original's long arithmetic.
static int16_t travel_scale(int16_t r, int32_t k) { return (int16_t)((int32_t)r * k / RAND_RANGE); }

// Every draw is written in its original function's body, so that a trace build's rand.tsv names it
// (TA-1.0.1.1 §4.6: the caller's __func__; brand.h).
#define TRAVEL_ROLL(k) travel_scale(brand_rand(&g_rand), (k))

// A 16-bit |a - b| as the original's CWD/XOR/SUB gives it: 8000h stays -8000h.
static int16_t travel_abs_diff(int16_t a, int16_t b)
{
    int16_t d = travel_s16((uint16_t)((uint16_t)a - (uint16_t)b));
    return d < 0 ? travel_s16((uint16_t)(0u - (uint16_t)d)) : d;
}

// Borland's LDIV, signed and truncating as C's; GD:RL-4 (CP_153 C-4, R-3): 80000000h / -1, the
// original's divide error, which the shipped game never reaches, wraps here.
static int32_t travel_div(int32_t a, int32_t b)
{
    if (b == -1) {
        return travel_s32(0u - (uint32_t)a);
    }
    return a / b;
}

// [DR-1.0.1 #153] A 32-bit field from two words in memory, the low one first (little-endian).
static int32_t travel_join(int16_t lo, int16_t hi)
{
    return travel_s32((uint32_t)(uint16_t)lo | (uint32_t)(uint16_t)hi << 16);
}

// [DR-1.0.1 #153] The course's last waypoint as the original reads it, g_route[(int8)route_legs -
// 1]. GD:RL-1 (Q-1), review of #153 cycle 1: route_legs 0 is reachable in the shipped game (Space
// pressed in the step before the tick docks or reaches the last waypoint, which clears the course:
// CODE_04E5.c 898-911, 953-954, 1000; game_loop runs that step before the skip), and the original
// then reads g_route[-1], the 24 bytes before g_route (DGROUP:8A5C-8A73): the last jam streak's
// dx, dy, len and color, the date and time, frame_count. Kept, as those World fields in
// little-endian halves (x = dx | dy, y = len | color, cell_x = year | day, cell_y = hour | minute,
// sys_x = second, sys_y = frame_count), read at each use as the original does.
static SPACE_POS travel_waypoint(void)
{
    const WorldDgroup *d = &g_world.dgroup;
    if (d->route_legs != 0) {
        return d->route[d->route_legs - 1];
    }
    const JAM_STREAK *s = &d->jam_streaks[JAM_STREAKS - 1];
    SPACE_POS p;
    p.x = travel_join(s->dx, s->dy);
    p.y = travel_join(s->len, s->color);
    p.cell_x = travel_join(d->year, d->day);
    p.cell_y = travel_join(d->hour, d->minute);
    p.sys_x = d->second;
    p.sys_y = travel_s32(d->frame_count);
    return p;
}

// TA-1.0.1.6 §4.3, §4.6 (CALENDAR_DAY's update; CP_153 C-1, D-2): once per new day, out of combat
// and not docking, the crew's identify_used cleared, the day's chance from the first planet with
// a loaded image (none: the walk's end, planet_count, which the mission's compares also use), the
// sun or wildspace, the mission's and the difficulty's, the days passed as a 16-bit |delta| (8000h
// stays negative: no roll), the mission's encounter, the story's, then a roll per day. GD §13's
// quirk kept: day_update_forced is cleared before its extra day is tested, so that day never
// counts. GD:RL-4 (AD-8; C-4): a walk past the 8 images, while still below planet_count, is
// FATAL_PORT before the read; the shipped game holds 8 planets. Original: SF3 travel_day_update
// (CODE_04E5:2F76)
void travel_day_update(void)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &g_world.dgroup;
    SF3_GAME *game = &g_world.game;
    MISSION *m = &game->mission;
    if (d->combat_state != 0 || d->docking != 0 ||
        (game->encounter_day == d->day && d->day_update_forced == 0)) {
        return;
    }
    d->day_update_forced = 0;
    for (int i = 0; i < CREW; i++) {
        g_party.crew[i].identify_used = 0;
    }
    int16_t planet = 0;
    while (planet < (int16_t)d->planet_count) {
        if (planet >= PLANET_IMAGES) {
            proc_fatal(FATAL_PORT, 0, "travel_day_update");
        }
        if (g_sf3.planet_images[planet] != NULL) {
            break;
        }
        planet++;
    }
    int16_t chance;
    if (planet < (int16_t)d->planet_count) {
        chance = CHANCE_PLANET;
    } else if (d->sun_dist < SUN_NEAR) {
        chance = CHANCE_SUN;
    } else {
        chance = CHANCE_WILD;
    }
    if (m->active != 0 && ((uint8_t)m->planet == planet || m->planet2 == planet)) {
        chance = travel_s16((uint16_t)(chance + m->chance));
    }
    if (g_prefs.difficulty == DIFFICULTY_EASY) {
        chance = travel_s16((uint16_t)(chance - DIFFICULTY_STEP));
    } else if (g_prefs.difficulty == DIFFICULTY_HARD) {
        chance = travel_s16((uint16_t)(chance + DIFFICULTY_STEP));
    }
    int16_t days = travel_abs_diff(game->encounter_day, d->day);
    // GD §13's quirk: day_update_forced was cleared above, so the extra day never counts.
    if (d->day_update_forced != 0) {
        days = travel_s16((uint16_t)(days + 1));
    }
    game->travel_days = travel_s16((uint16_t)(game->travel_days + days));
    game->encounter_day = d->day;
    if (m->active != 0 && (m->flags & MISSION_FLAG_DONE) == 0 &&
        (m->state & MISSION_STATE_BLOCK) == 0) {
        bool met;
        if (m->planet == MISSION_AT_SYS) {
            met = m->sys_x == d->ship_obj.pos.sys_x && m->sys_y == d->ship_obj.pos.sys_y;
        } else if ((uint8_t)m->planet == planet) {
            met = true;
        } else {
            met = TRAVEL_ROLL(PERCENT) < MISSION_CHANCE;
        }
        if (met) {
            game->mission_encounter = 1;
            m->state |= MISSION_STATE_MET;
            chance = travel_s16((uint16_t)(chance + MISSION_BONUS));
        }
    }
    if (d->story_stage == STORY_STAGE_1 && travel_abs_diff(d->story_arg, d->day) > STORY_DAYS) {
        chance = STORY_CHANCE;
        d->story_trigger = 1;
    }
    for (int16_t i = 0; i < days; i++) {
        if (TRAVEL_ROLL(PERCENT) < chance) {
            encounter_start();
            return;
        }
    }
}

// TA-1.0.1.6 §4.6 (CP_153 C-2, D-3): GD:RL-10 (§4.1 DOS environment): the original's DOS-4 test
// has no counterpart, so the field starts for the DOS other than 4 the port is. Not docking: the
// field's spawn chance and 12 debris, in_asteroid_field 2 (set to 1, then incremented), the clock
// copied, a duration of 5-19, the lookout's warning; a ship spelljamming stops (autopilot off,
// spelljam_set_mode(0), view_frame_draw); then, as spelljamming reads after that, six debris at
// 5000-9999, or the 12 debris cleared and six at 600-2599 (30 %) or 2000-3999 (the branch the
// shipped game never takes: CP_153 R-1); the 5 % encounter while still not docking. Original: SF3
// asteroid_field_enter (CODE_04E5:31ED)
void asteroid_field_enter(void)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &g_world.dgroup;
    SF3_GAME *game = &g_world.game;
    if (d->docking != 0) {
        return;
    }
    d->spawn_chance = FIELD_SPAWN_CHANCE;
    d->debris_max = FIELD_DEBRIS_MAX;
    d->in_asteroid_field = 1;
    game->asteroid_day = d->day;
    game->asteroid_hour = d->hour;
    game->asteroid_minute = d->minute;
    game->asteroid_second = d->second;
    game->asteroid_duration = (int32_t)TRAVEL_ROLL(FIELD_DURATION_SPREAD) + FIELD_DURATION_BASE;
    if (g_party.crew_positions[LOOKOUT_POSITION] != 0) {
        // The const cast space_internal.h allows: textwin_print writes nothing into this text.
        textwin_print((char *)str_asteroid_field_ahead, FIELD_COLOR);
    }
    d->in_asteroid_field = (uint8_t)(d->in_asteroid_field + 1);
    if (d->ship_obj.spelljamming != 0) {
        d->autopilot = 0;
        spelljam_set_mode(0);
        view_frame_draw();
    }
    if (d->ship_obj.spelljamming == 0) {
        for (int i = 0; i < FIELD_SPAWNS; i++) {
            debris_spawn(
                &g_world,
                travel_s16((uint16_t)(FIELD_SPAWN_FAR + TRAVEL_ROLL(FIELD_SPAWN_FAR_SPREAD))),
                &g_rand);
        }
    } else {
        for (int i = 0; i < FIELD_DEBRIS; i++) {
            d->debris[i].view = 0;
        }
        int16_t base = TRAVEL_ROLL(PERCENT) < FIELD_SPLIT ? FIELD_SPAWN_NEAR : FIELD_SPAWN_MID;
        for (int i = 0; i < FIELD_SPAWNS; i++) {
            debris_spawn(&g_world,
                         travel_s16((uint16_t)(TRAVEL_ROLL(FIELD_SPAWN_JAM_SPREAD) + base)),
                         &g_rand);
        }
    }
    if (d->docking == 0 && TRAVEL_ROLL(PERCENT) < FIELD_ENCOUNTER) {
        encounter_start();
    }
}

// TA-1.0.1.6 §4.3, §4.6 (CP_153 C-3, D-4): eta_days steps (1 for 0, none for a negative) towards
// the course's last waypoint by signed truncating 32-bit quotients computed first; each step a day,
// CALENDAR_DAY, the year's carry after day 365 (signed), CALENDAR_MINUTE, then a stop in combat or
// at an asteroid field (15 in 1000). A stop writes no position; only the last step puts the ship on
// the waypoint's six fields, 100 cells short with docking 0 in combat or in a field. fast_travel 0
// always. route_legs 0 takes the original's route[-1] (travel_waypoint; #153 cycle 2). GD:RL-4
// (AD-8; C-4): route_legs above 2, where the original read past route[1] and which nothing writes
// (only 0, 1 and 2 are: OVL10, CODE_0FC6:1633), is FATAL_PORT before any read. Original: SF3
// travel_skip_to_destination (CODE_04E5:33CE)
void travel_skip_to_destination(void)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &g_world.dgroup;
    SF3_GAME *game = &g_world.game;
    // [DR-1.0.1 #153] Cycle 2: only route_legs above 2 is unreachable.
    if (d->route_legs > ROUTE_LEGS_MAX) {
        proc_fatal(FATAL_PORT, 0, "travel_skip_to_destination");
    }
    int16_t steps = game->eta_days == 0 ? 1 : game->eta_days;
    SPACE_POS to = travel_waypoint();
    SPACE_POS *pos = &d->ship_obj.pos;
    int32_t dx = travel_div(travel_s32((uint32_t)to.sys_x - (uint32_t)pos->sys_x), steps);
    int32_t dy = travel_div(travel_s32((uint32_t)to.sys_y - (uint32_t)pos->sys_y), steps);
    int16_t i = 0;
    while (i < steps) {
        pos->sys_x = travel_s32((uint32_t)pos->sys_x + (uint32_t)dx);
        pos->sys_y = travel_s32((uint32_t)pos->sys_y + (uint32_t)dy);
        d->day = travel_s16((uint16_t)(d->day + 1));
        // In place of the original's travel_day_update() (TA-1.0.1.6 §4.3).
        tick_calendar_run(CALENDAR_DAY);
        if (d->day > YEAR_LAST_DAY) {
            d->year = travel_s16((uint16_t)(d->year + 1));
            d->day = 0;
        }
        // In place of the original's air_daily_update() (TA-1.0.1.6 §4.3).
        tick_calendar_run(CALENDAR_MINUTE);
        if (d->combat_state != 0) {
            break;
        }
        if (TRAVEL_ROLL(ASTEROID_ROLLS) < ASTEROID_CHANCE) {
            asteroid_field_enter();
            break;
        }
        i++;
    }
    if (i == steps) {
        // [DR-1.0.1 #153] Read again after the steps, as the original does (with route_legs 0
        // the waypoint's cell_x holds the stepped date).
        *pos = travel_waypoint();
        // combat_state is 0 whenever the last step completes (the loop stops first); kept.
        if (d->combat_state != 0 || d->in_asteroid_field != 0) {
            pos->cell_x = travel_s32((uint32_t)pos->cell_x - FIELD_CELLS_SHORT);
            pos->cell_y = travel_s32((uint32_t)pos->cell_y - FIELD_CELLS_SHORT);
            d->docking = 0;
        }
    }
    d->fast_travel = 0;
}
