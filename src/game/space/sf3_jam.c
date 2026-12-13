// [DR-1.0.1 #160] game/space: spelljamming and the course autopilot (TA-1.0.1.6 §4.1, §4.2, §4.6,
// §12 seam 3, AD-1, AD-6, AD-8; GD-1.0.1 RL-1, RL-4, PD-67; IP-1.0.1.6 §1; coding plan CP_160 D-1
// to D-6): spelljam_set_mode, spelljam_start, ship_turn_to_course (a rule function of TA-1.0.1.6
// §4.6), ship_move_update and course_steer_update, with g_collision_names and the strings only
// spelljam_start reads (TA-1.0.1.6 §4.2). SJ_decomp src/sf3/CODE_0BC5.c, CODE_0FC6.c and SF3's
// disassembly (linear 1CB6F-1CEBD, 1EBBD-1ECA0 with its jump table at CS:3007, 2111B-21378,
// 21EB9-224B4, 23BDD-23C22); docs/game/sf3-combat.md "Flight modes and the clock",
// "Spelljamming", "Movement", "The course autopilot", "Quirks"; docs/analysis/rtl.md (LXMUL@,
// LXLSH@, LXRSH@, LDIV@, labs).
#include "game/space/space.h"
#include "space_internal.h"

#include "audio/audio.h"
#include "engine/gui/gui.h"
#include "engine/proc/proc.h"
#include "engine/text/text.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// The strings and the table, each under its original name with its DGROUP offset (TA-1.0.1.6
// §4.2; CP_160 D-1): spelljam_start is their only reader. g_collision_names is indexed by
// SF3_GAME.collision, which ship_collision_test sets to 1-3 right before the read.
SPACE_STRING(str_collide_none, 5, "NONE");                                            /* 0845 */
SPACE_STRING(str_collide_ship, 7, "A SHIP");                                          /* 084A */
SPACE_STRING(str_collide_asteroid, 12, "AN ASTEROID");                                /* 0851 */
SPACE_STRING(str_collide_planet, 9, "A PLANET");                                      /* 085D */
SPACE_STRING(str_collide_sun, 6, "A SUN");                                            /* 0866 */
SPACE_STRING(str_no_helmsman_jam, 35, "CAN'T SPELLJAM WITHOUT A HELMSMAN.");          /* 0893 */
SPACE_STRING(str_too_close_to_jam_fmt, 39, "SORRY %s, TOO CLOSE TO %s TO SPELLJAM."); /* 086C */

static const char *const g_collision_names[5] = {str_collide_none, str_collide_ship,
                                                 str_collide_asteroid, str_collide_planet,
                                                 str_collide_sun}; /* 0770 */
_Static_assert(sizeof g_collision_names / sizeof g_collision_names[0] == 5, "0770");

// The flight modes (CP_160 C-1): 0 normal flight, 1-4 spelljamming, each mode's speed (the
// original's switch, as one table: entry 0 is never read); the sound of starting to spelljam from
// normal flight, its volume and pan; the 20 streaks.
enum { MODE_NORMAL = 0, MODE_CELLS = 1, MODE_CELLS_FAST = 2, MODE_SYS = 3, MODE_SYS_FAST = 4 };
static const int16_t jam_mode_speeds[MODE_SYS_FAST + 1] = {0, 15, 250, 2, 24};
enum { SOUND_JAM = 6, SOUND_VOLUME = 6000, SOUND_PAN = 6001, STREAKS = 20 };

// The angles (1024 to the circle) and the fixed point (4096 is 1.0); the turn by 1 within 6, else
// by 4 (CP_160 C-2); the ram's course test (more than 5 off) and its doubling below 400 (C-4).
enum {
    ANGLE_MASK = 0x3FF,
    ANGLE_HALF = 0x200,
    ANGLE_FULL = 0x400,
    FIX_SHIFT = 12,
    TURN_NEAR = 6,
    TURN_FINE = 1,
    TURN_COARSE = 4,
    COURSE_SLACK = 5,
    NEAR_DOUBLE = 400
};

// The autopilot (CP_160 C-5): the sun's detour below 305 and its offsets 7Fh and 381h; the
// navigation message 3; the course's last distance reset; the waypoint below 10, its cells' fast
// mode from 7000, the slow mode below 50; the steer when the distance grew by more than 2; the
// degrees' divisor (heading << 12 / 11651); the waypoints.
enum {
    SUN_DETOUR = 305,
    DETOUR_LEFT = 0x7F,
    DETOUR_RIGHT = 0x381,
    NAV_AVOID_SUN = 3,
    LAST_DIST_RESET = -100,
    WAYPOINT_NEAR = 10,
    CELLS_FAST_FROM = 7000,
    SYS_SLOW_BELOW = 50,
    STEER_SLACK = 2,
    DEGREE_DIVISOR = 11651,
    WAYPOINTS = 2,
    DETOUR_LEGS = 2
};

// spelljam_start (CP_160 C-6): the helmsman's bridge position; the box's and the line's colours;
// the collision test's range and size; the 30 dust; the field left (3); the course message 2; the
// ETA's divisor (109227: 26.7 system units an hour) and the day's hours; the mission's bits.
enum {
    POSITION_HELM = 2,
    COLOR_BOX = 0x20,
    COLOR_LINE = 0x14,
    JAM_RANGE = 5000,
    JAM_SIZE = 1100,
    DUST = 30,
    FIELD_LEAVING = 3,
    COURSE_MESSAGE_START = 2,
    ETA_DIVISOR = 109227,
    HOURS_PER_DAY = 24,
    MISSION_FLAG_DONE = 1,
    MISSION_STATE_DONE = 8
};

// The captain's name copied NUL-ended (CP_152 D-5).
enum { CAPTAIN_NAME = sizeof g_party.crew[0].name };

// The 8-, 16- and 32-bit wraps the original's registers make, without an implementation-defined
// conversion (CODE_GUIDELINE; as sf3_move.c's).
static int8_t jam_s8(uint8_t v) { return v < 0x80u ? (int8_t)v : (int8_t)((int16_t)v - 0x100); }

static int16_t jam_s16(uint16_t v)
{
    return v < 0x8000u ? (int16_t)v : (int16_t)((int32_t)v - 0x10000);
}

static int32_t jam_s32(uint32_t v) { return v < 0x80000000u ? (int32_t)v : -(int32_t)~v - 1; }

static int32_t jam_add(int32_t a, int32_t b) { return jam_s32((uint32_t)a + (uint32_t)b); }

static int32_t jam_sub(int32_t a, int32_t b) { return jam_s32((uint32_t)a - (uint32_t)b); }

// LXMUL@: the low 32 bits of the product.
static int32_t jam_mul(int32_t a, int32_t b) { return jam_s32((uint32_t)a * (uint32_t)b); }

// LXLSH@: the low 32 bits of the shift, through uint32_t.
static int32_t jam_shl(int32_t v, int n) { return jam_s32((uint32_t)v << n); }

// LXRSH@ by 12: arithmetic, rounding down (as util_sar2, on the unsigned bits).
static int32_t jam_sar12(int32_t v)
{
    uint32_t u = (uint32_t)v;
    uint32_t r = (u >> FIX_SHIFT) | ((u & 0x80000000u) != 0u ? 0xFFF00000u : 0u);
    return jam_s32(r);
}

// Borland's labs: -2^31 stays negative (GD:RL-1; C's labs(LONG_MIN) is undefined).
static int32_t jam_labs(int32_t v) { return v < 0 && v != INT32_MIN ? -v : v; }

// CP_160 C-3: isqrt_long of the 32-bit wrapped sum of LXMUL's squares, as a signed long.
static int32_t jam_dist(int32_t dx, int32_t dy)
{
    return jam_s32(isqrt_long((uint32_t)dy * (uint32_t)dy + (uint32_t)dx * (uint32_t)dx));
}

// CP_160 C-3: the bearing of (dx, dy) at distance dist (at least 1): q the low word of
// LDIV(LXLSH(dx, 12), dist), sign-extended; a = -fix_asin(-q) for a negative q, else fix_asin(q);
// dy below 0: 200h - a, else dx below 0: a + 400h; 16-bit. Draws nothing.
static int16_t jam_bearing(int32_t dx, int32_t dy, int32_t dist)
{
    int16_t q = jam_s16((uint16_t)(uint32_t)(jam_shl(dx, FIX_SHIFT) / dist));
    int16_t a = 0;
    if (q < 0) {
        a = jam_s16((uint16_t)(0u - (uint16_t)fix_asin((uint16_t)(0u - (uint16_t)q))));
    } else {
        a = fix_asin((uint16_t)q);
    }
    if (dy < 0) {
        a = jam_s16((uint16_t)(ANGLE_HALF - (uint16_t)a));
    } else if (dx < 0) {
        a = jam_s16((uint16_t)((uint16_t)a + ANGLE_FULL));
    }
    return a;
}

// CP_160 C-5: a heading's degrees as the course message shows them: the low word of
// LDIV(heading zero-extended << 12, 11651), which stays below 8000h.
static uint16_t jam_degrees(uint16_t heading)
{
    return (uint16_t)(((uint32_t)heading << FIX_SHIFT) / DEGREE_DIVISOR);
}

// [DR-1.0.1 #171] [DR-1.0.1 #375]
// TA-1.0.1.6 §4.6, §12 seam 3 (CP_160 C-1, D-2): the flight mode. From normal flight a nonzero
// mode with the sound on plays sound 6.
// The mode compared unsigned with 4 (5 up and the negatives change nothing else). 0: while
// spelljamming, the speed back to game.ship.speed's byte, sign-extended; the clock's rate 0;
// spelljamming 0; the 20 streaks' active 0. 1-4: the clock's rate, spelljamming the mode, the
// speed 15, 250, 2 or 24.
// Original: SF3 spelljam_set_mode (CODE_0BC5:2F2D)
void spelljam_set_mode(int16_t mode)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &g_world.dgroup;
    SPACE_OBJECT *ship = &d->ship_obj;
    if (ship->spelljamming == MODE_NORMAL && mode != MODE_NORMAL && g_prefs.sound != 0) {
        mel_sound_play(SOUND_JAM, SOUND_VOLUME, SOUND_PAN);
    }
    uint16_t m = (uint16_t)mode;
    if (m == MODE_NORMAL) {
        if (ship->spelljamming != MODE_NORMAL) {
            ship->speed = jam_s8(g_world.game.ship.speed);
        }
        clock_set_rate(&g_world, MODE_NORMAL);
        ship->spelljamming = MODE_NORMAL;
        for (int i = 0; i < STREAKS; i++) {
            d->jam_streaks[i].active = 0;
        }
    } else if (m <= MODE_SYS_FAST) {
        clock_set_rate(&g_world, (int16_t)m);
        ship->spelljamming = (int16_t)m;
        ship->speed = jam_mode_speeds[m];
    }
}

// TA-1.0.1.6 §4.6's rule function (CP_160 C-2, D-3): w's autopilot turn. d = heading - course
// (16-bit), + 400h when negative (16-bit: still negative for a heading outside 0-3FFh); d up to
// 200h turns to port, by 1 when d is 6 or less, else by 4; above 200h to starboard by 4 (the
// original's test for 6 or less there is dead); & 3FFh. No helmsman needed.
// Original: SF3 ship_turn_to_course (CODE_0FC6:3BDD)
void ship_turn_to_course(World *w)
{
    SJ_TRACE_FN();
    SPACE_OBJECT *ship = &w->dgroup.ship_obj;
    uint16_t heading = (uint16_t)ship->heading;
    int16_t diff = jam_s16((uint16_t)(heading - w->dgroup.course_heading));
    if (diff < 0) {
        diff = jam_s16((uint16_t)((uint16_t)diff + ANGLE_FULL));
    }
    if (diff <= ANGLE_HALF) {
        heading = (uint16_t)(heading - (diff <= TURN_NEAR ? TURN_FINE : TURN_COARSE));
    } else {
        heading = (uint16_t)(heading + TURN_COARSE);
    }
    ship->heading = jam_s16((uint16_t)(heading & ANGLE_MASK));
}

// TA-1.0.1.6 §4.6, §12 seam 3 (CP_160 C-4, D-4): our ship's step. On a course with the autopilot:
// heading on the course (16-bit) puts the jam mode on (spelljam_set_mode, then spelljamming it);
// else normal flight, speed 0 and ship_turn_to_course. Otherwise a ram order: helm_faster, the
// enemy's offset in the common frame, doubled once when nearer than 400 (32-bit), its bearing (C-3)
// plus a nonzero ram_aim_offset, & 3FFh; more than 5 off the course (16-bit, not modulo 400h) it
// becomes the course and helm_turn_to_course steers. Then space_object_move. GD-1.0.1 PD-67
// (#160 cycle 2, owner answer): a distance of 0 after the doubling (our ship on the enemy's or the
// wreck's point, or the squares wrapping to 0), where the original divided by 0 ("Divide error"),
// clears the order (ram_order 0, as a collision does) and steers nothing, so the ship moves on at
// its heading and speed and flies under normal helm from the next step.
// Original: SF3 ship_move_update (CODE_0FC6:111B)
void ship_move_update(void)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &g_world.dgroup;
    SF3_GAME *game = &g_world.game;
    SPACE_OBJECT *ship = &d->ship_obj;
    if (d->route_legs != 0 && d->autopilot != 0) {
        if (d->course_heading == (uint16_t)ship->heading) {
            spelljam_set_mode((int16_t)d->jam_mode);
            ship->spelljamming = (int16_t)d->jam_mode;
        } else {
            spelljam_set_mode(MODE_NORMAL);
            ship->speed = 0;
            ship_turn_to_course(&g_world);
        }
    } else if (game->ram_order != 0) {
        // [DR-1.0.1 #219]
        helm_faster(&g_world, &g_party, &g_rand);
        int32_t ax = 0;
        int32_t ay = 0;
        int32_t bx = 0;
        int32_t by = 0;
        space_pos_common_frame(&ship->pos, &d->enemy_obj.pos, &ax, &ay, &bx, &by);
        int32_t dx = jam_sub(bx, ax);
        int32_t dy = jam_sub(by, ay);
        int32_t dist = jam_dist(dx, dy);
        if (dist < NEAR_DOUBLE) {
            dx = jam_mul(dx, 2);
            dy = jam_mul(dy, 2);
            dist = jam_dist(dx, dy);
        }
        if (dist == 0) {
            // [DR-1.0.1 #160] GD-1.0.1 PD-67: the order cleared, nothing steered.
            game->ram_order = 0;
        } else {
            uint16_t a = (uint16_t)jam_bearing(dx, dy, dist);
            if (game->ram_aim_offset != 0) {
                a = (uint16_t)(a + game->ram_aim_offset);
            }
            a &= ANGLE_MASK;
            int16_t off = jam_s16((uint16_t)(a - d->course_heading));
            int16_t mag = off < 0 ? jam_s16((uint16_t)(0u - (uint16_t)off)) : off;
            if (mag > COURSE_SLACK) {
                d->course_heading = a;
                // [DR-1.0.1 #219]
                helm_turn_to_course(&g_world, &g_party, &g_sf3);
            }
        }
    }
    space_object_move(ship);
}

// The waypoint's offset from our ship in system squares (CP_160 C-5), 32-bit wrapping.
static void jam_offset_sys(const SPACE_POS *wp, const SPACE_POS *pos, int32_t *dx, int32_t *dy)
{
    *dx = jam_sub(wp->sys_x, pos->sys_x);
    *dy = jam_sub(wp->sys_y, pos->sys_y);
}

// CP_160 C-5: the sun's detour into route[0]: its x, y and cells 0, its sys our ship's moved by
// twice sun_dist (32-bit) along heading + 7Fh when the sun lies to port (x' below 0, x' =
// LXRSH(-sys_x cos a + -sys_y sin a, 12), a = 400h - heading), else + 381h, & 3FFh; two legs, the
// last distance -100; route_leg unchanged.
static void jam_sun_detour(WorldDgroup *d)
{
    const SPACE_OBJECT *ship = &d->ship_obj;
    SPACE_POS *r0 = &d->route[0];
    d->sun_detour = 1;
    d->nav_message = NAV_AVOID_SUN;
    r0->x = 0;
    r0->y = 0;
    r0->cell_x = 0;
    r0->cell_y = 0;
    int32_t nx = jam_sub(0, ship->pos.sys_x);
    int32_t ny = jam_sub(0, ship->pos.sys_y);
    int16_t a = jam_s16((uint16_t)(ANGLE_FULL - (uint16_t)ship->heading));
    int32_t xr = jam_sar12(jam_add(jam_mul(nx, fix_cos(a)), jam_mul(ny, fix_sin(a))));
    uint16_t side = xr < 0 ? DETOUR_LEFT : DETOUR_RIGHT;
    int32_t reach = jam_shl(d->sun_dist, 1);
    int16_t angle = jam_s16((uint16_t)(((uint16_t)ship->heading + side) & ANGLE_MASK));
    r0->sys_x = jam_add(ship->pos.sys_x, jam_sar12(jam_mul(reach, fix_sin(angle))));
    r0->sys_y = jam_add(ship->pos.sys_y, jam_sar12(jam_mul(reach, fix_cos(angle))));
    d->route_legs = DETOUR_LEGS;
    d->course_last_dist = LAST_DIST_RESET;
}

// The jam mode chosen and set (CP_160 C-5).
static void jam_mode_set(WorldDgroup *d, uint8_t mode)
{
    d->jam_mode = mode;
    spelljam_set_mode((int16_t)mode);
}

// TA-1.0.1.6 §4.6, §12 seam 3 (CP_160 C-5, D-5): the autopilot's step. Without a course nothing is
// written. Not yet detoured and sun_dist below 305 (signed): the sun's detour. Then the waypoint
// route[route_leg] (the byte sign-extended): within 10 system units (C-3's distance), the ship put
// on its system square (course_align_to_waypoint when not exactly there) and the cells measured:
// mode 1 below 7000, else 2. Otherwise, not aligned and an axis' Borland labs below the speed
// (sign-extended): course_align_to_waypoint and the distance again; mode 3 below 50, else 4. When
// the distance exceeds the last one + 2 (32-bit): the offsets doubled while the distance is below
// 400 and they are not both 0 (at most 32 passes), a distance of 0 taken as 400, the bearing (C-3)
// & 3FFh becomes the course, course_message + 1 (8-bit) when its degrees change. Last, the distance
// into course_last_dist. GD:RL-4 (AD-8; CP_160 C-7): a route_leg outside 0-1, where the original
// read past g_route, is FATAL_PORT after the detour and before the waypoint's first read; only 0
// and 1 are ever written (as wildspace_tick's).
// Original: SF3 course_steer_update (CODE_0FC6:1EB9)
void course_steer_update(void)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &g_world.dgroup;
    SPACE_OBJECT *ship = &d->ship_obj;
    SPACE_POS *pos = &ship->pos;
    if (d->route_legs == 0) {
        return;
    }
    if (d->sun_detour == 0 && d->sun_dist < SUN_DETOUR) {
        jam_sun_detour(d);
    }
    int8_t leg = jam_s8(d->route_leg);
    if (leg < 0 || leg >= WAYPOINTS) {
        proc_fatal(FATAL_PORT, 0, "course_steer_update");
    }
    const SPACE_POS *wp = &d->route[leg];
    int32_t dx = 0;
    int32_t dy = 0;
    jam_offset_sys(wp, pos, &dx, &dy);
    int32_t dist = jam_dist(dx, dy);
    if (dist < WAYPOINT_NEAR) {
        if (dx != 0 || dy != 0) {
            // [DR-1.0.1 #219]
            course_align_to_waypoint(&g_world);
            pos->sys_x = wp->sys_x;
            pos->sys_y = wp->sys_y;
        }
        dx = jam_sub(wp->cell_x, pos->cell_x);
        dy = jam_sub(wp->cell_y, pos->cell_y);
        dist = jam_dist(dx, dy);
        jam_mode_set(d, dist < CELLS_FAST_FROM ? MODE_CELLS : MODE_CELLS_FAST);
    } else {
        int32_t speed = ship->speed;
        if (d->course_aligned == 0 && (jam_labs(dx) < speed || jam_labs(dy) < speed)) {
            // [DR-1.0.1 #219]
            course_align_to_waypoint(&g_world);
            jam_offset_sys(wp, pos, &dx, &dy);
            dist = jam_dist(dx, dy);
        }
        jam_mode_set(d, dist < SYS_SLOW_BELOW ? MODE_SYS : MODE_SYS_FAST);
    }
    if (jam_add(d->course_last_dist, STEER_SLACK) < dist) {
        int32_t d2 = dist;
        while (d2 < NEAR_DOUBLE && (dx != 0 || dy != 0)) {
            dx = jam_mul(dx, 2);
            dy = jam_mul(dy, 2);
            d2 = jam_dist(dx, dy);
        }
        if (d2 == 0) {
            d2 = NEAR_DOUBLE;
        }
        uint16_t a = (uint16_t)((uint16_t)jam_bearing(dx, dy, d2) & ANGLE_MASK);
        if (jam_degrees(a) != jam_degrees(d->course_heading)) {
            d->course_message = (uint8_t)(d->course_message + 1u);
        }
        d->course_heading = a;
    }
    d->course_last_dist = dist;
}

// GD:RL-4 (AD-8 (a); CP_160 C-7): the panel's last button where spelljam_start reads it; NULL,
// where the original read through it, is FATAL_PORT. The shipped game always has one.
static GADGET *jam_panel(void)
{
    if (g_panel_last_button == NULL) {
        proc_fatal(FATAL_PORT, 0, "spelljam_start");
    }
    return g_panel_last_button;
}

// The travel panel back in combat_disengage's place (CP_160 C-6): button_panel_redraw, the panel's
// next the travel buttons, then the dispatcher's reset and the buttons drawn (course: the buttons
// first), then combat_disengage. The panel is tested before the redraw (the original writes
// through it after; button_panel_redraw neither moves g_panel_last_button nor keeps a change of
// its next), so a NULL one ends in the fatal and not in the redraw's (CP_160 D-6).
static void jam_disengage(bool course)
{
    GADGET *panel = jam_panel();
    button_panel_redraw();
    panel->next = g_sf3.nspace_buttons;
    if (course) {
        gui_redraw_buttons(g_sf3.nspace_buttons);
        gui_dispatch(g_screen_buttons, NULL, NULL, -1);
    } else {
        gui_dispatch(g_screen_buttons, NULL, NULL, -1);
        gui_redraw_buttons(g_sf3.nspace_buttons);
    }
    combat_disengage();
}

// The mission's pending day: active, neither flags bit 0 nor state bit 3 (CP_160 C-6).
static void jam_mission_day(WorldDgroup *d, const MISSION *m)
{
    if (m->active != 0 && (m->flags & MISSION_FLAG_DONE) == 0 &&
        (m->state & MISSION_STATE_DONE) == 0) {
        d->day_update_forced = 1;
    }
}

// CP_160 C-6: the ETA from route[0] (after a detour, its point): t = LDIV(LXLSH(dist_approx of the
// ship's 32-bit offset from it in system squares, 12), 109227), h its low word; days h / 24, hours
// h - 24 x days (16-bit, truncating).
static void jam_eta(const WorldDgroup *d, SF3_GAME *game)
{
    const SPACE_POS *pos = &d->ship_obj.pos;
    int32_t dist =
        dist_approx(jam_sub(pos->sys_x, d->route[0].sys_x), jam_sub(pos->sys_y, d->route[0].sys_y));
    int16_t hours = jam_s16((uint16_t)(uint32_t)(jam_shl(dist, FIX_SHIFT) / ETA_DIVISOR));
    int16_t days = (int16_t)(hours / HOURS_PER_DAY);
    game->eta_days = days;
    game->eta_hours = jam_s16((uint16_t)((uint16_t)hours - (uint16_t)(days * HOURS_PER_DAY)));
}

// TA-1.0.1.6 §4.6, §12 seam 3 (CP_160 C-6, D-6): SPELLJAM. No helmsman (bridge position 2): the
// box, nothing else. Too close (ship_collision_test(5000, 1100) 0): the line "SORRY <captain>, TOO
// CLOSE TO <what> TO SPELLJAM." in 14h, collision 0. Else the view ahead and the 30 dust cleared.
// Without a course: with the combat panel shown (the panel's next), the travel panel back
// (button_panel_redraw, the chain, the dispatcher reset, the buttons drawn) and combat_disengage;
// a field left (3); the autopilot off; mode 4. With one: in combat the same, the buttons drawn
// before the dispatcher's reset; the field; course message 2, not aligned, no detour, the
// autopilot on, the last distance -100; mode 4; course_steer_update; the ETA; view_frame_draw.
// Both: a pending mission forces the day's update. GD:RL-4 (AD-8 (a); CP_160 C-7): no panel button
// where the original reads it (the manual branch always, the course branch in combat) is
// FATAL_PORT. The captain's name is copied NUL-ended before formatting (CP_152 D-5).
// Original: SF3 spelljam_start (CODE_0BC5:0EDF)
void spelljam_start(void)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &g_world.dgroup;
    SF3_GAME *game = &g_world.game;
    if (g_party.crew_positions[POSITION_HELM] == 0) {
        gui_message_box(str_no_helmsman_jam, COLOR_BOX, 0, 0);
        return;
    }
    if (ship_collision_test(&g_world, JAM_RANGE, JAM_SIZE) == 0) {
        char captain[CAPTAIN_NAME + 1];
        memcpy(captain, g_party.crew[0].name, CAPTAIN_NAME);
        captain[CAPTAIN_NAME] = '\0';
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_too_close_to_jam_fmt, captain,
                 g_collision_names[game->collision]);
        textwin_print(g_sprintf_buf, COLOR_LINE);
        game->collision = 0;
        return;
    }
    d->ship_obj.view = 0;
    for (int i = 0; i < DUST; i++) {
        d->space_dust[i].active = 0;
    }
    if (d->route_legs == 0) {
        if (jam_panel()->next == g_sf3.combat_buttons) {
            jam_disengage(false);
        }
        if (d->in_asteroid_field != 0) {
            d->in_asteroid_field = FIELD_LEAVING;
        }
        d->autopilot = 0;
        spelljam_set_mode(MODE_SYS_FAST);
    } else {
        if (d->combat_state != 0) {
            jam_disengage(true);
        }
        if (d->in_asteroid_field != 0) {
            d->in_asteroid_field = FIELD_LEAVING;
        }
        d->course_message = COURSE_MESSAGE_START;
        d->course_aligned = 0;
        d->sun_detour = 0;
        d->autopilot = 1;
        d->course_last_dist = LAST_DIST_RESET;
        spelljam_set_mode(MODE_SYS_FAST);
        course_steer_update();
        jam_eta(d, game);
        view_frame_draw();
    }
    jam_mission_day(d, &game->mission);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
