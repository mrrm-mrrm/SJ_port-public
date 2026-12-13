// [DR-1.0.1 #228] game/space: the helm (TA-1.0.1.8 §4.1, §4.2, §4.4, §5, §12 seam 3, AD-1, AD-4,
// AD-17; GD-1.0.1 RL-1, RL-4, RL-8, §13 "Ship combat"; IP-1.0.1.8 T-3.1; coding plan CP_228 D-1 to
// D-8): helm_turn_right, helm_slower, helm_turn_left, helm_faster, helm_turn_to_course, the enemy's
// enemy_helm_idle, enemy_helm_turn_right, enemy_helm_slower, enemy_helm_turn_left and
// enemy_helm_faster, course_align_to_waypoint and jam_mode_auto_select, with g_turn_rates,
// g_speed_change_frames and the string only these read (TA-1.0.1.8 §4.2). helm_faster,
// helm_turn_to_course, the enemy's five and course_align_to_waypoint are rule functions on a
// caller's World, PARTY, scene state and stream (TA-1.0.1.8 §4.4, AD-4); the other four read
// g_world, g_party and g_sf3, since they reach spelljam_set_mode's sound or textwin_print (§12 seam
// 3). SJ_decomp src/sf3/CODE_0BC5.c, CODE_0FC6.c and SF3's disassembly (linear 1CEBE-1D4BA,
// 1E0EF-1E501, 21BA8-21EB8, 23C23-23DAB); docs/game/sf3-combat.md "The helm", "The course
// autopilot", "Quirks"; docs/formats/SHI.md (maneuver); docs/platform/util.md (dist_approx).
#include "game/space/space.h"
#include "space_internal.h"

#include "engine/proc/proc.h"
#include "engine/text/text.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// The six maneuver classes (SHI.md: the shipped game's 0, 2-5), the tables they index (TA-1.0.1.8
// §4.2; CP_228 D-1): the turn's full rate per frame and the frames a speed change waits. helm 4
// (the major helm) waits 4 frames whatever the class, and reads neither table.
enum { CLASSES = 6, HELM_MAJOR = 4, HELM_MAJOR_FRAMES = 4 };
static const uint8_t g_turn_rates[CLASSES] = {13, 11, 9, 7, 5, 3}; /* 0708 */
_Static_assert(sizeof g_turn_rates / sizeof g_turn_rates[0] == CLASSES, "0708");
static const int32_t g_speed_change_frames[CLASSES] = {4, 8, 12, 16, 20, 24}; /* 070E */
_Static_assert(sizeof g_speed_change_frames / sizeof g_speed_change_frames[0] == CLASSES, "070E");
SPACE_STRING(str_breaking_off_ram_fmt, 30, "BREAKING OFF RAM ATTEMPT, %s."); /* 08B6 */

// The refusals (CP_228 F-5): the helmsman's bridge position; the navigation messages (no
// helmsman, grappled, out of the jam); the break's line colour; the turn's two senses.
enum {
    POSITION_HELM = 2,
    NAV_NO_HELMSMAN = 4,
    NAV_GRAPPLED = 5,
    NAV_JAM_OFF = 6,
    COLOR_LINE = 0x14,
    TURN_LEFT = -1,
    TURN_RIGHT = 1
};

// The lines (CP_228 F-4): the need's divisor, the d20's base, faces and range; the enemy's
// reverse floor (F-3).
enum { LINE_DIVISOR = 10, CUT_BASE = 10, D20 = 20, RAND_RANGE = 0x8000, ENEMY_REVERSE = -2 };

// The angles and the course (CP_228 F-6, F-8): 1024 to the circle, the dead band to port, the
// quadrants' upper bounds and headings, the cell at the square's edge, the degrees' divisor
// (heading << 12 / 11651), the two waypoints.
enum {
    ANGLE_MASK = 0x3FF,
    ANGLE_HALF = 0x200,
    ANGLE_FULL = 0x400,
    DEAD_BAND = 13,
    QUAD_NORTH_TOP = 0x80,
    QUAD_EAST_TOP = 0x180,
    QUAD_SOUTH_TOP = 0x280,
    QUAD_WEST_TOP = 0x380,
    QUAD_NORTH = 0,
    QUAD_EAST = 0x100,
    QUAD_SOUTH = 0x200,
    QUAD_WEST = 0x300,
    CELL_EDGE = 25000,
    LAST_DIST_ALIGNED = 25000,
    FIX_SHIFT = 12,
    DEGREE_DIVISOR = 11651,
    WAYPOINTS = 2
};

// jam_mode_auto_select (CP_228 F-7): the modes, the walk's start, the near test, the slow mode's
// bound, the cells' bounds, the eight planets.
enum {
    MODE_CELLS = 1,
    MODE_CELLS_FAST = 2,
    MODE_SYS = 3,
    MODE_SYS_FAST = 4,
    NEAREST_START = 100000,
    PLANET_NEAR = 10,
    SYS_SLOW_BELOW = 50,
    CELLS_FAST_FROM = 7000,
    CELLS_FAR_ABOVE = 29000,
    PLANETS = 8
};

// The captain's name copied NUL-ended (CP_152 D-5).
enum { CAPTAIN_NAME = sizeof g_party.crew[0].name };

// The 16- and 32-bit wraps the original's registers make, without an implementation-defined
// conversion (CODE_GUIDELINE; as sf3_jam.c's).
static int16_t helm_s16(uint16_t v)
{
    return v < 0x8000u ? (int16_t)v : (int16_t)((int32_t)v - 0x10000);
}

static int8_t helm_s8(uint8_t v) { return v < 0x80u ? (int8_t)v : (int8_t)((int16_t)v - 0x100); }

static int32_t helm_s32(uint32_t v) { return v < 0x80000000u ? (int32_t)v : -(int32_t)~v - 1; }

static int32_t helm_sub(int32_t a, int32_t b) { return helm_s32((uint32_t)a - (uint32_t)b); }

// rng's next d20, 0-19 (r x 20 / 8000h, the original's LDIV of a positive product). A macro, so
// that a trace build records the draw under the ported function's name (as sf3_crew.c's
// CREW_DRAW; CP_228 D-1).
#define HELM_D20(rng) ((int16_t)((int32_t)brand_rand(rng) * D20 / RAND_RANGE))

// CP_228 F-2 (AD-17 (c)): maneuver's turn rate. The original read the byte signed into the six;
// outside 0-5 it read the neighbours, which the shipped game never asks for: FATAL_PORT name.
static uint8_t helm_rate(uint8_t maneuver, const char *name)
{
    if (maneuver >= CLASSES) {
        proc_fatal(FATAL_PORT, 0, name);
    }
    return g_turn_rates[maneuver];
}

// CP_228 F-2, F-3: the frames a speed change waits: 4 for helm 4 (no table read), else maneuver's,
// with helm_rate's fatal.
static uint32_t helm_frames(uint8_t helm, uint8_t maneuver, const char *name)
{
    if (helm == HELM_MAJOR) {
        return HELM_MAJOR_FRAMES;
    }
    if (maneuver >= CLASSES) {
        proc_fatal(FATAL_PORT, 0, name);
    }
    return (uint32_t)g_speed_change_frames[maneuver];
}

// CP_228 F-1: a turn of obj by sense at rate. Within rate frames (32-bit unsigned) of since, the
// heading moves by turn_rate sign-extended, which then grows by 1 while below rate (unsigned
// bytes); later turn_rate is 1 and the heading moves by rate. The heading 16-bit, & 3FFh.
static void helm_turn(SPACE_OBJECT *obj, uint32_t frame, uint32_t since, uint8_t rate,
                      uint8_t *turn_rate, int sense)
{
    uint16_t step = 0;
    if (frame - since <= (uint32_t)rate) {
        step = (uint16_t)(int16_t)helm_s8(*turn_rate);
        if (rate > *turn_rate) {
            *turn_rate = (uint8_t)(*turn_rate + 1u);
        }
    } else {
        *turn_rate = 1;
        step = rate;
    }
    uint16_t heading = (uint16_t)obj->heading;
    heading = (uint16_t)(sense > 0 ? heading + step : heading - step);
    obj->heading = helm_s16((uint16_t)(heading & ANGLE_MASK));
}

// CP_228 F-3: a speed change is due when more than wait frames (32-bit unsigned) passed since.
static bool helm_speed_due(uint32_t frame, uint32_t since, uint32_t wait)
{
    return frame - since > wait;
}

// CP_228 F-4: the lines' need, the smaller ship's tonnage / 10 (signed, truncating; ours when
// equal).
static int16_t helm_lines_need(const SF3_GAME *game)
{
    int16_t t = game->ship.tonnage > game->enemy.tonnage ? game->enemy.tonnage : game->ship.tonnage;
    return (int16_t)(t / LINE_DIVISOR);
}

// CP_228 F-4: the number a member's d20 must reach to cut a line: attack - (10 - gunnery).
static int16_t helm_cut_target(int8_t attack, uint8_t gunnery)
{
    return (int16_t)(attack - (CUT_BASE - gunnery));
}

// CP_228 F-5: the ram order broken off: ram_order 0, then "BREAKING OFF RAM ATTEMPT, <captain>."
// in 14h, the 26-byte name copied NUL-ended (CP_152 D-5).
static void helm_ram_break(World *w, const PARTY *party)
{
    w->game.ram_order = 0;
    char captain[CAPTAIN_NAME + 1];
    memcpy(captain, party->crew[0].name, CAPTAIN_NAME);
    captain[CAPTAIN_NAME] = '\0';
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_breaking_off_ram_fmt, captain);
    textwin_print(g_sprintf_buf, COLOR_LINE);
}

// CP_228 F-5: our helm's first two refusals for a turn or slower: no helmsman (nav_message 4), then
// spelljamming (mode 0, the autopilot off). True when the helm acts.
static bool helm_ours_acts(void)
{
    if (g_party.crew_positions[POSITION_HELM] == 0) {
        g_world.dgroup.nav_message = NAV_NO_HELMSMAN;
        return false;
    }
    if (g_world.dgroup.ship_obj.spelljamming != 0) {
        spelljam_set_mode(0);
        g_world.dgroup.autopilot = 0;
        return false;
    }
    return true;
}

// CP_228 F-8: a heading's degrees as the course message shows them: the low word of
// LDIV(heading zero-extended << 12, 11651) (a copy of sf3_jam.c's jam_degrees).
static uint16_t helm_degrees(uint16_t heading)
{
    return (uint16_t)(((uint32_t)heading << FIX_SHIFT) / DEGREE_DIVISOR);
}

// TA-1.0.1.8 §4.4, §12 seam 3 (CP_228 F-1, F-2, F-5, D-2): our turn to starboard on g_world. No
// helmsman: nav_message 4. Spelljamming: mode 0 and the autopilot off. Else the ramp or the full
// rate by our maneuver class, then a ram order broken off. FATAL_PORT for a class outside 0-5.
// Original: SF3 helm_turn_right (CODE_0BC5:124B)
void helm_turn_right(void)
{
    SJ_TRACE_FN();
    if (!helm_ours_acts()) {
        return;
    }
    SF3_GAME *game = &g_world.game;
    uint8_t rate = helm_rate(game->ship.maneuver, "helm_turn_right");
    helm_turn(&g_world.dgroup.ship_obj, g_world.dgroup.frame_count, game->helm_frame, rate,
              &g_sf3.turn_rate, TURN_RIGHT);
    if (game->ram_order != 0) {
        helm_ram_break(&g_world, &g_party);
    }
}

// TA-1.0.1.8 §4.4, §12 seam 3 (CP_228 F-2 to F-5, D-3): our speed down on g_world and g_rand. No
// helmsman: nav_message 4. Spelljamming: mode 0, the autopilot off, nav_message 6. Our lines on the
// enemy (F-4) hold us unless cut (nav_message 5); released, both bytes 0. Then speed - 1 when the
// wait passed, floored at -reverse_speed_max, and a ram order broken off. FATAL_PORT for a class
// outside 0-5 with a helm other than 4.
// Original: SF3 helm_slower (CODE_0BC5:1375)
void helm_slower(void)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &g_world.dgroup;
    SF3_GAME *game = &g_world.game;
    if (g_party.crew_positions[POSITION_HELM] == 0) {
        d->nav_message = NAV_NO_HELMSMAN;
        return;
    }
    if (d->ship_obj.spelljamming != 0) {
        spelljam_set_mode(0);
        d->autopilot = 0;
        d->nav_message = NAV_JAM_OFF;
        return;
    }
    if (game->enemy_grapple_lines != 0) {
        int16_t need = helm_lines_need(game);
        if (game->enemy_grapple_lines >= need) {
            if (game->fire == 0) {
                int16_t target = helm_cut_target(game->crew_attack, game->enemy.gunnery);
                for (int16_t i = 0; i < g_party.spare_crew; i++) {
                    if (HELM_D20(&g_rand) >= target) {
                        game->enemy_grapple_lines = (uint8_t)(game->enemy_grapple_lines - 1u);
                    }
                }
            }
            if (game->enemy_grapple_lines >= need) {
                d->nav_message = NAV_GRAPPLED;
                return;
            }
            game->enemy_grapple_lines = 0;
            game->grapple_lines = 0;
        }
    }
    uint32_t wait = helm_frames(game->ship.helm, game->ship.maneuver, "helm_slower");
    if (!helm_speed_due(d->frame_count, game->speed_frame, wait)) {
        return;
    }
    d->ship_obj.speed = helm_s16((uint16_t)((uint16_t)d->ship_obj.speed - 1u));
    game->speed_frame = d->frame_count;
    int16_t floor = helm_s16((uint16_t)(0u - (uint16_t)d->reverse_speed_max));
    if (floor > d->ship_obj.speed) {
        d->ship_obj.speed = floor;
    }
    if (game->ram_order != 0) {
        helm_ram_break(&g_world, &g_party);
    }
}

// TA-1.0.1.8 §4.4, §12 seam 3 (CP_228 F-1, F-2, F-5, D-2): our turn to port, as helm_turn_right's.
// Original: SF3 helm_turn_left (CODE_0BC5:1560)
void helm_turn_left(void)
{
    SJ_TRACE_FN();
    if (!helm_ours_acts()) {
        return;
    }
    SF3_GAME *game = &g_world.game;
    uint8_t rate = helm_rate(game->ship.maneuver, "helm_turn_left");
    helm_turn(&g_world.dgroup.ship_obj, g_world.dgroup.frame_count, game->helm_frame, rate,
              &g_sf3.turn_rate, TURN_LEFT);
    if (game->ram_order != 0) {
        helm_ram_break(&g_world, &g_party);
    }
}

// TA-1.0.1.8 §4.4's rule function (AD-4; CP_228 F-2 to F-5, F-9, D-3): our speed up on w, party
// and rng. No helmsman: nav_message 4. Spelljamming: nothing. Our lines on the enemy hold us
// unless cut, one d20 per spare crew member while no fire burns (nav_message 5 while held); then
// speed + 1 when the wait passed, capped at game.ship.speed's byte. A ram order stays. FATAL_PORT
// for a class outside 0-5 with a helm other than 4.
// Original: SF3 helm_faster (CODE_0BC5:168A)
void helm_faster(World *w, PARTY *party, BorlandRand *rng)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &w->dgroup;
    SF3_GAME *game = &w->game;
    if (party->crew_positions[POSITION_HELM] == 0) {
        d->nav_message = NAV_NO_HELMSMAN;
        return;
    }
    if (d->ship_obj.spelljamming != 0) {
        return;
    }
    if (game->enemy_grapple_lines != 0) {
        int16_t need = helm_lines_need(game);
        if (game->enemy_grapple_lines >= need) {
            if (game->fire == 0) {
                int16_t target = helm_cut_target(game->crew_attack, game->enemy.gunnery);
                for (int16_t i = 0; i < party->spare_crew; i++) {
                    if (HELM_D20(rng) >= target) {
                        game->enemy_grapple_lines = (uint8_t)(game->enemy_grapple_lines - 1u);
                    }
                }
            }
            if (game->enemy_grapple_lines >= need) {
                d->nav_message = NAV_GRAPPLED;
                return;
            }
            game->enemy_grapple_lines = 0;
            game->grapple_lines = 0;
        }
    }
    uint32_t wait = helm_frames(game->ship.helm, game->ship.maneuver, "helm_faster");
    if (!helm_speed_due(d->frame_count, game->speed_frame, wait)) {
        return;
    }
    d->ship_obj.speed = helm_s16((uint16_t)((uint16_t)d->ship_obj.speed + 1u));
    game->speed_frame = d->frame_count;
    int16_t cap = helm_s8(game->ship.speed);
    if (cap < d->ship_obj.speed) {
        d->ship_obj.speed = cap;
    }
}

// TA-1.0.1.8 §4.4's rule function (AD-4; CP_228 F-1, F-2, D-5): the enemy's helm without a turn:
// w's enemy_helm_frame the frame count (32-bit), s's enemy_turn_rate 1.
// Original: SF3 enemy_helm_idle (CODE_0BC5:245F)
void enemy_helm_idle(World *w, Sf3SceneState *s)
{
    SJ_TRACE_FN();
    w->game.enemy_helm_frame = w->dgroup.frame_count;
    s->enemy_turn_rate = 1;
}

// TA-1.0.1.8 §4.4's rule function (AD-4; CP_228 F-1, F-2, D-5): the enemy's turn to starboard by
// its class, with s's enemy_turn_rate; no refusal and no ram break. FATAL_PORT for a class outside
// 0-5.
// Original: SF3 enemy_helm_turn_right (CODE_0BC5:247C)
void enemy_helm_turn_right(World *w, Sf3SceneState *s)
{
    SJ_TRACE_FN();
    uint8_t rate = helm_rate(w->game.enemy.maneuver, "enemy_helm_turn_right");
    helm_turn(&w->dgroup.enemy_obj, w->dgroup.frame_count, w->game.enemy_helm_frame, rate,
              &s->enemy_turn_rate, TURN_RIGHT);
}

// TA-1.0.1.8 §4.4's rule function (AD-4; CP_228 F-2 to F-4, F-9, D-5): the enemy's speed down on w
// and rng. Its lines on us (grapple_lines) hold it unless its spare crew cuts them (d20s against
// our gunnery, while no fire burns on it); released, both bytes 0. Then speed - 1 when the wait
// passed, floored at -2. FATAL_PORT for a class outside 0-5 with a helm other than 4.
// Original: SF3 enemy_helm_slower (CODE_0BC5:2505)
void enemy_helm_slower(World *w, BorlandRand *rng)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &w->dgroup;
    SF3_GAME *game = &w->game;
    if (game->grapple_lines != 0) {
        int16_t need = helm_lines_need(game);
        if (game->grapple_lines >= need) {
            if (game->enemy_fire == 0) {
                int16_t target = helm_cut_target(game->enemy_crew_attack, game->ship.gunnery);
                for (int16_t i = 0; i < w->enemy_crew.enemy_spare_crew; i++) {
                    if (HELM_D20(rng) >= target) {
                        game->grapple_lines = (uint8_t)(game->grapple_lines - 1u);
                    }
                }
            }
            if (game->grapple_lines >= need) {
                return;
            }
            game->enemy_grapple_lines = 0;
            game->grapple_lines = 0;
        }
    }
    uint32_t wait = helm_frames(game->enemy.helm, game->enemy.maneuver, "enemy_helm_slower");
    if (!helm_speed_due(d->frame_count, game->enemy_speed_frame, wait)) {
        return;
    }
    d->enemy_obj.speed = helm_s16((uint16_t)((uint16_t)d->enemy_obj.speed - 1u));
    game->enemy_speed_frame = d->frame_count;
    if (d->enemy_obj.speed < ENEMY_REVERSE) {
        d->enemy_obj.speed = ENEMY_REVERSE;
    }
}

// TA-1.0.1.8 §4.4's rule function (AD-4; CP_228 F-1, F-2, D-5): the enemy's turn to port, as
// enemy_helm_turn_right's.
// Original: SF3 enemy_helm_turn_left (CODE_0BC5:266F)
void enemy_helm_turn_left(World *w, Sf3SceneState *s)
{
    SJ_TRACE_FN();
    uint8_t rate = helm_rate(w->game.enemy.maneuver, "enemy_helm_turn_left");
    helm_turn(&w->dgroup.enemy_obj, w->dgroup.frame_count, w->game.enemy_helm_frame, rate,
              &s->enemy_turn_rate, TURN_LEFT);
}

// TA-1.0.1.8 §4.4's rule function (AD-4; CP_228 F-2 to F-4, F-9, D-5; GD-1.0.1 §13's kept item):
// the enemy's speed up on w and rng. It enters the lines' test on our lines on it
// (enemy_grapple_lines) but measures and cuts its lines on us (grapple_lines), as the original
// does; released, both bytes 0. Then speed + 1 when the wait passed, capped at enemy.speed's byte.
// FATAL_PORT for a class outside 0-5 with a helm other than 4.
// Original: SF3 enemy_helm_faster (CODE_0BC5:26F8)
void enemy_helm_faster(World *w, BorlandRand *rng)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &w->dgroup;
    SF3_GAME *game = &w->game;
    if (game->enemy_grapple_lines != 0) {
        int16_t need = helm_lines_need(game);
        if (game->grapple_lines >= need) {
            if (game->enemy_fire == 0) {
                int16_t target = helm_cut_target(game->enemy_crew_attack, game->ship.gunnery);
                for (int16_t i = 0; i < w->enemy_crew.enemy_spare_crew; i++) {
                    if (HELM_D20(rng) >= target) {
                        game->grapple_lines = (uint8_t)(game->grapple_lines - 1u);
                    }
                }
            }
            if (game->grapple_lines >= need) {
                return;
            }
            game->enemy_grapple_lines = 0;
            game->grapple_lines = 0;
        }
    }
    uint32_t wait = helm_frames(game->enemy.helm, game->enemy.maneuver, "enemy_helm_faster");
    if (!helm_speed_due(d->frame_count, game->enemy_speed_frame, wait)) {
        return;
    }
    d->enemy_obj.speed = helm_s16((uint16_t)((uint16_t)d->enemy_obj.speed + 1u));
    game->enemy_speed_frame = d->frame_count;
    int16_t cap = helm_s8(game->enemy.speed);
    if (cap < d->enemy_obj.speed) {
        d->enemy_obj.speed = cap;
    }
}

// TA-1.0.1.8 §4.4's rule function (AD-4, AD-17 (c); CP_228 F-8, D-7): w's ship put on the edge of
// the waypoint's system square it enters. course_aligned + 1 (8-bit), course_last_dist 25000, x and
// y 0; by course_heading the quadrant (north 0 above 380h or up to 80h, east 100h to 180h, south
// 200h to 280h, west 300h above), the cell at 25000 behind along the travel and 0 across it, the
// sys along the travel taken from route[route_leg]; course_message + 1 (8-bit) when the
// quadrant's degrees differ from the old course's; the quadrant becomes the course. A route_leg
// outside 0-1 (the byte signed), where the original read past g_route, is FATAL_PORT before any
// write; its one caller already refuses it.
// Original: SF3 course_align_to_waypoint (CODE_0FC6:1BA8)
void course_align_to_waypoint(World *w)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &w->dgroup;
    int8_t leg = helm_s8(d->route_leg);
    if (leg < 0 || leg >= WAYPOINTS) {
        proc_fatal(FATAL_PORT, 0, "course_align_to_waypoint");
    }
    const SPACE_POS *wp = &d->route[leg];
    SPACE_POS *pos = &d->ship_obj.pos;
    d->course_aligned = (uint8_t)(d->course_aligned + 1u);
    d->course_last_dist = LAST_DIST_ALIGNED;
    pos->x = 0;
    pos->y = 0;
    uint16_t h = d->course_heading;
    uint16_t quadrant = 0;
    if (h > QUAD_WEST_TOP || h <= QUAD_NORTH_TOP) {
        quadrant = QUAD_NORTH;
        pos->cell_x = 0;
        pos->cell_y = -CELL_EDGE;
        pos->sys_x = wp->sys_x;
    } else if (h <= QUAD_EAST_TOP) {
        quadrant = QUAD_EAST;
        pos->cell_x = -CELL_EDGE;
        pos->cell_y = 0;
        pos->sys_y = wp->sys_y;
    } else if (h <= QUAD_SOUTH_TOP) {
        quadrant = QUAD_SOUTH;
        pos->cell_x = 0;
        pos->cell_y = CELL_EDGE;
        pos->sys_x = wp->sys_x;
    } else {
        quadrant = QUAD_WEST;
        pos->cell_x = CELL_EDGE;
        pos->cell_y = 0;
        pos->sys_y = wp->sys_y;
    }
    if (helm_degrees(quadrant) != helm_degrees(h)) {
        d->course_message = (uint8_t)(d->course_message + 1u);
    }
    d->course_heading = quadrant;
}

// The jam mode chosen and set (CP_228 F-7).
static void helm_jam_mode(WorldDgroup *d, uint8_t mode)
{
    d->jam_mode = mode;
    spelljam_set_mode((int16_t)mode);
}

// TA-1.0.1.8 §4.4, §12 seam 3 (AD-17 (c); CP_228 F-7, D-6): the jam mode by the nearest planet on
// g_world. The sun's warning: mode 3, no planet read. Else the first strictly nearest planet by
// dist_approx of the system offsets (32-bit), from 100000: from 10 on mode 3 below 50, else 4;
// nearer, by its cells' dist_approx mode 1 below 7000, 3 above 29000, else 2. Each choice sets
// jam_mode, then spelljam_set_mode. The walk reaching planet 8 below planet_count, where the
// original read past g_planets, is FATAL_PORT (the count is 8 in every game).
// Original: SF3 jam_mode_auto_select (CODE_0FC6:1D18)
void jam_mode_auto_select(void)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &g_world.dgroup;
    const SPACE_POS *pos = &d->ship_obj.pos;
    if (d->sun_warning != 0) {
        helm_jam_mode(d, MODE_SYS);
        return;
    }
    int32_t best = NEAREST_START;
    int chosen = -1;
    for (int i = 0; i < d->planet_count; i++) {
        if (i >= PLANETS) {
            proc_fatal(FATAL_PORT, 0, "jam_mode_auto_select");
        }
        const SPACE_POS *p = &d->planets[i].pos;
        int32_t dist = dist_approx(helm_sub(p->sys_x, pos->sys_x), helm_sub(p->sys_y, pos->sys_y));
        if (dist < best) {
            best = dist;
            chosen = i;
        }
    }
    if (best >= PLANET_NEAR) {
        helm_jam_mode(d, best < SYS_SLOW_BELOW ? MODE_SYS : MODE_SYS_FAST);
        return;
    }
    const SPACE_POS *p = &d->planets[chosen].pos;
    int32_t cells = dist_approx(helm_sub(p->cell_x, pos->cell_x), helm_sub(p->cell_y, pos->cell_y));
    if (cells < CELLS_FAST_FROM) {
        helm_jam_mode(d, MODE_CELLS);
    } else if (cells > CELLS_FAR_ABOVE) {
        helm_jam_mode(d, MODE_SYS);
    } else {
        helm_jam_mode(d, MODE_CELLS_FAST);
    }
}

// TA-1.0.1.8 §4.4's rule function (AD-4; CP_228 F-6, D-4; GD-1.0.1 §13's kept item): our helm
// toward w's course. d = heading - course_heading (16-bit), + 400h when negative: above 200h a
// turn to starboard, above 13 to port, else helm_idle (the dead band works only to port: the
// original's test of 13 or less among the starboard turns can never hold, so the port has none).
// A turn needs a helmsman (else nav_message 4) and uses s's turn_rate; no spelljamming test and no
// ram break. FATAL_PORT for a class outside 0-5 at a turn.
// Original: SF3 helm_turn_to_course (CODE_0FC6:3C23)
void helm_turn_to_course(World *w, PARTY *party, Sf3SceneState *s)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &w->dgroup;
    int16_t diff = helm_s16((uint16_t)((uint16_t)d->ship_obj.heading - d->course_heading));
    if (diff < 0) {
        diff = helm_s16((uint16_t)((uint16_t)diff + ANGLE_FULL));
    }
    if (diff <= DEAD_BAND) {
        helm_idle(w, s);
        return;
    }
    if (party->crew_positions[POSITION_HELM] == 0) {
        d->nav_message = NAV_NO_HELMSMAN;
        return;
    }
    uint8_t rate = helm_rate(w->game.ship.maneuver, "helm_turn_to_course");
    helm_turn(&d->ship_obj, d->frame_count, w->game.helm_frame, rate, &s->turn_rate,
              diff > ANGLE_HALF ? TURN_RIGHT : TURN_LEFT);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
