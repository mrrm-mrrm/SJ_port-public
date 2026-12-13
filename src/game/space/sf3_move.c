// [DR-1.0.1 #159] game/space: positions, movement and the planets (TA-1.0.1.6 §4.1, §4.2, §4.6,
// AD-1, AD-6, AD-8; GD-1.0.1 RL-1, RL-2, RL-4, §13; IP-1.0.1.6 §1; coding plan CP_159 D-1 to
// D-10): space_pos_common_frame, space_object_move, planet_orbit_steps_due, planet_orbit_advance,
// ship_at_planet, planet_in_jam_path, ship_collision_test, ship_leave_planet and helm_idle, rule
// functions of TA-1.0.1.6 §4.6, with g_dock_range_table, the table only they read (TA-1.0.1.6
// §4.2). SJ_decomp src/sf3/CODE_09FC.c, CODE_0FC6.c, CODE_0BC5.c and SF3's disassembly (linear
// 1B0B3-1B627, 1C378-1C6DF, 1CEBE-1CEDA, 1ECA1-1EE14, 21379-2165C, 216EB-219F9, 219FA-21BA7,
// 224B5-226C2); docs/game/sf3-combat.md "Movement, the clock and the planets", "Collisions",
// "Quirks"; docs/game/sf3-navigation.md "The view's effects", "Quirks"; docs/analysis/rtl.md
// (LXMUL@, LDIV@, LXRSH@, labs).
#include "game/space/space.h"
#include "space_internal.h"

#include "engine/proc/proc.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"

#include <stdbool.h>
#include <stdint.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// The table, under its original name with its DGROUP offset (TA-1.0.1.6 §4.2; CP_159 D-1): the
// docking ranges by level; these functions read only level 2 (32 cells).
static const int32_t g_dock_range_table[8] = {0, 3, 0x20, 0x140, 0x500, 0xC80, 1, 2}; /* 012D */
_Static_assert(sizeof g_dock_range_table / sizeof g_dock_range_table[0] == 8, "012D");

// The rules (CP_159 C-1 to C-9): the docking level the originals fix and the divisor every caller
// passes; the carry limit of x, y and the cells; the neighbour cell's offset, (int)50000 in the
// original's 16 bits, so 3CB0h (15536) and FFFFC350h (-15536) where 50000 was meant (the quirk:
// sf3-navigation.md "Quirks"); the debris' activity range and the range that is halved; the
// fixed-point one; the angle mask, the full turn and the half turn; the leave's speed; the flight
// modes (0 the x, y step, 1-2 cells, 3-4 systems); the period units and the calendar (the
// 1440-minute day: GD §13); the planets and debris records; the near test's cell limit.
enum {
    DOCK_LEVEL = 2,
    DOCK_DIVISOR = 2,
    CARRY_LIMIT = 25000,
    FRAME_NEXT = 0x3CB0,
    FRAME_BACK = -15536,
    DEBRIS_ACTIVE_RANGE = 4500,
    RANGE_HALVED_ABOVE = 500,
    FIX_ONE = 0x1000,
    FIX_SHIFT = 12,
    ANGLE_MASK = 0x3FF,
    ANGLE_FULL = 0x400,
    ANGLE_HALF = 0x200,
    LEAVE_SPEED = 12,
    MODE_STEP = 0,
    MODE_CELLS = 1,
    MODE_CELLS_FAST = 2,
    MODE_SYS_FAST = 4,
    UNIT_MINUTES = 1,
    UNIT_HOURS = 2,
    UNIT_DAYS = 3,
    DAYS_PER_YEAR = 365,
    MINUTES_PER_DAY = 1440,
    HOURS_PER_DAY = 24,
    MINUTES_PER_HOUR = 60,
    PLANETS = 8,
    DEBRIS = 12,
    NEAR_CELLS = 2,
    ERROR_PERIOD_ZERO = 0x3FC
};
_Static_assert(FRAME_BACK == 50000 - 0x10000 && FRAME_NEXT == -FRAME_BACK, "(int)50000");

// The 16- and 32-bit wraps the original's registers make, without an implementation-defined
// conversion (CODE_GUIDELINE; as sf3_tick.c's).
static int16_t move_s16(uint16_t v)
{
    return v < 0x8000u ? (int16_t)v : (int16_t)((int32_t)v - 0x10000);
}

static int32_t move_s32(uint32_t v) { return v < 0x80000000u ? (int32_t)v : -(int32_t)~v - 1; }

static int32_t move_add(int32_t a, int32_t b) { return move_s32((uint32_t)a + (uint32_t)b); }

static int32_t move_sub(int32_t a, int32_t b) { return move_s32((uint32_t)a - (uint32_t)b); }

// LXMUL@: the low 32 bits of the product.
static int32_t move_mul(int32_t a, int32_t b) { return move_s32((uint32_t)a * (uint32_t)b); }

// LXRSH@ by 12: arithmetic, rounding down (as util_sar2, on the unsigned bits).
static int32_t move_sar12(int32_t v)
{
    uint32_t u = (uint32_t)v;
    uint32_t r = (u >> FIX_SHIFT) | ((u & 0x80000000u) != 0u ? 0xFFF00000u : 0u);
    return move_s32(r);
}

// LDIV@, signed and truncating as C's; GD:RL-4 (CP_159 C-10): 80000000h / -1, the original's
// divide error, which the shipped game never reaches, wraps here (as sf3_travel.c's travel_div).
static int32_t move_div(int32_t a, int32_t b)
{
    if (b == -1) {
        return move_s32(0u - (uint32_t)a);
    }
    return a / b;
}

// Within the neighbour cells: Borland's labs of the 32-bit difference below 2, where
// labs(-2^31) stays negative and passes (GD:RL-1; C's labs(LONG_MIN) is undefined).
static bool move_near(int32_t a, int32_t b)
{
    int32_t diff = move_sub(a, b);
    return diff == INT32_MIN || (diff > -NEAR_CELLS && diff < NEAR_CELLS);
}

// GD:RL-4 (AD-8; CP_159 C-10, D-1): a planet outside the 8, which only a crafted World's
// planet_count reaches, is FATAL_PORT with the function's name.
static PLANET *move_planet(World *w, int16_t planet, const char *fn)
{
    if (planet < 0 || planet >= PLANETS) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    return &w->dgroup.planets[planet];
}

// b's coordinate in a's cell along one axis (CP_159 C-1): as it is in a's cell; b's cell the
// lower, + 15536 (3CB0h); the higher, -15536 - v (FFFFC350h - v); 32-bit wrapping.
static int32_t move_neighbour(int32_t v, int32_t b_cell, int32_t a_cell)
{
    if (b_cell == a_cell) {
        return v;
    }
    if (b_cell < a_cell) {
        return move_add(v, FRAME_NEXT);
    }
    return move_sub(FRAME_BACK, v);
}

// TA-1.0.1.6 §4.6 (CP_159 C-1, D-2): a and b in one frame. The same system and cells: their x, y;
// the same system and cells within 1 on each axis: a's x, y and b's moved by move_neighbour (the
// 50000 quirk: GD:RL-1); the same system otherwise: the four cells; else the four sys. Each field
// compared as a 32-bit equality. The original's fourth test repeats the same-system test and is
// dead.
// Original: SF3 space_pos_common_frame (CODE_09FC:10C3)
void space_pos_common_frame(SPACE_POS *a, SPACE_POS *b, int32_t *ax, int32_t *ay, int32_t *bx,
                            int32_t *by)
{
    SJ_TRACE_FN();
    bool same_sys = a->sys_x == b->sys_x && a->sys_y == b->sys_y;
    if (same_sys && a->cell_x == b->cell_x && a->cell_y == b->cell_y) {
        *ax = a->x;
        *ay = a->y;
        *bx = b->x;
        *by = b->y;
        return;
    }
    if (!same_sys) {
        *ax = a->sys_x;
        *ay = a->sys_y;
        *bx = b->sys_x;
        *by = b->sys_y;
        return;
    }
    if (!move_near(a->cell_x, b->cell_x) || !move_near(a->cell_y, b->cell_y)) {
        *ax = a->cell_x;
        *ay = a->cell_y;
        *bx = b->cell_x;
        *by = b->cell_y;
        return;
    }
    *ax = a->x;
    *ay = a->y;
    *bx = move_neighbour(b->x, b->cell_x, a->cell_x);
    *by = move_neighbour(b->y, b->cell_y, a->cell_y);
}

// One carry: the field above 25000 becomes exactly -25000 and the next level + 1; below -25000,
// exactly 25000 and - 1 (signed 32-bit tests, 32-bit wrapping adds).
static void move_carry_up(int32_t *field, int32_t *next)
{
    if (*field > CARRY_LIMIT) {
        *field = -CARRY_LIMIT;
        *next = move_add(*next, 1);
    }
}

static void move_carry_down(int32_t *field, int32_t *next)
{
    if (*field < -CARRY_LIMIT) {
        *field = CARRY_LIMIT;
        *next = move_sub(*next, 1);
    }
}

// TA-1.0.1.6 §4.6 (CP_159 C-2, D-3): one step of obj by its flight mode, spelljamming compared
// unsigned with 4 (5 up and the negatives skip the step): mode 0 the speed + 1 away from 0 (16
// bits) on x, y; modes 1-2 the speed on the cells, 3-4 on the sys; each axis += LXRSH(LXMUL(speed,
// fix_sin / fix_cos(heading)), 12), 32-bit wrapping. Then the carries, each once, in this order:
// x, y, cell_x, cell_y above 25000, then the same four below -25000.
// Original: SF3 space_object_move (CODE_0FC6:1379)
void space_object_move(SPACE_OBJECT *obj)
{
    SJ_TRACE_FN();
    SPACE_POS *p = &obj->pos;
    uint16_t mode = (uint16_t)obj->spelljamming;
    if (mode <= MODE_SYS_FAST) {
        int16_t speed = obj->speed;
        int32_t *px = &p->sys_x;
        int32_t *py = &p->sys_y;
        if (mode == MODE_STEP) {
            if (speed > 0) {
                speed = move_s16((uint16_t)((uint16_t)speed + 1u));
            } else if (speed < 0) {
                speed = move_s16((uint16_t)((uint16_t)speed - 1u));
            }
            px = &p->x;
            py = &p->y;
        } else if (mode <= MODE_CELLS_FAST) {
            px = &p->cell_x;
            py = &p->cell_y;
        }
        *px = move_add(*px, move_sar12(move_mul(speed, fix_sin(obj->heading))));
        *py = move_add(*py, move_sar12(move_mul(speed, fix_cos(obj->heading))));
    }
    move_carry_up(&p->x, &p->cell_x);
    move_carry_up(&p->y, &p->cell_y);
    move_carry_up(&p->cell_x, &p->sys_x);
    move_carry_up(&p->cell_y, &p->sys_y);
    move_carry_down(&p->x, &p->cell_x);
    move_carry_down(&p->y, &p->cell_y);
    move_carry_down(&p->cell_x, &p->sys_x);
    move_carry_down(&p->cell_y, &p->sys_y);
}

// TA-1.0.1.6 §4.6 (CP_159 C-3, D-4): the orbit steps w's planet owes. Δyear, Δday, Δhour, Δminute
// since its orbit date as 16-bit differences; by period_unit 1 ((Δy x 365 + Δd) x 1440 + Δh x 60 +
// Δm) minutes (the 1440-minute day: GD §13), 2 (Δy x 365 + Δd) x 24 + Δh hours, 3 Δy x 365 + Δd
// days, 32-bit wrapping; LDIV by the period, the quotient's low word & 3FFh. GD:RL-4 (AD-8;
// CP_159 C-10): another unit, where the original summed into two uninitialized stack words
// (GD:RL-2), is FATAL_PORT. A period of 0 is the original's own test: error_exit(3FCh) before the
// division (TA-1.0.1.6 §4.1, U§4.10; the issue's decision on CP_159 R-1).
// Original: SF3 planet_orbit_steps_due (CODE_0FC6:19FA)
int16_t planet_orbit_steps_due(World *w, int16_t planet)
{
    SJ_TRACE_FN();
    const PLANET *p = move_planet(w, planet, "planet_orbit_steps_due");
    const WorldDgroup *d = &w->dgroup;
    int32_t dy = move_s16((uint16_t)((uint16_t)d->year - (uint16_t)p->orbit_year));
    int32_t dd = move_s16((uint16_t)((uint16_t)d->day - (uint16_t)p->orbit_day));
    int32_t dh = move_s16((uint16_t)((uint16_t)d->hour - (uint16_t)p->orbit_hour));
    int32_t dm = move_s16((uint16_t)((uint16_t)d->minute - (uint16_t)p->orbit_minute));
    int32_t days = move_add(move_mul(dy, DAYS_PER_YEAR), dd);
    int32_t time = 0;
    switch (p->period_unit) {
    case UNIT_MINUTES:
        time =
            move_add(move_add(move_mul(days, MINUTES_PER_DAY), move_mul(dh, MINUTES_PER_HOUR)), dm);
        break;
    case UNIT_HOURS:
        time = move_add(move_mul(days, HOURS_PER_DAY), dh);
        break;
    case UNIT_DAYS:
        time = days;
        break;
    default:
        proc_fatal(FATAL_PORT, 0, "planet_orbit_steps_due");
    }
    if (p->period == 0) {
        error_exit(ERROR_PERIOD_ZERO);
    }
    int32_t q = move_div(time, p->period);
    return (int16_t)((uint32_t)q & ANGLE_MASK);
}

// TA-1.0.1.6 §4.6 (CP_159 C-4, D-5): w's planet moved along its orbit: angle + steps (16 bits) &
// 3FFh; the new sys = LDIV(LXMUL(orbit, fix_sin / fix_cos(angle)), 1000h), truncating toward 0;
// the clock (year ... frame_count) copied to orbit_year ... orbit_frame; when the planet's old sys
// is our ship's, the ship's sys, all 12 debris' (wherever they are) and, with enemy_present, the
// enemy's take the new one; then the planet's. x, y and the cells stay. FATAL_PORT for a planet
// outside 0-7.
// Original: SF3 planet_orbit_advance (CODE_0FC6:183C)
void planet_orbit_advance(World *w, int16_t planet, int16_t steps)
{
    SJ_TRACE_FN();
    PLANET *p = move_planet(w, planet, "planet_orbit_advance");
    WorldDgroup *d = &w->dgroup;
    p->angle = move_s16((uint16_t)(((uint16_t)p->angle + (uint16_t)steps) & ANGLE_MASK));
    int32_t sys_x = move_div(move_mul(p->orbit, fix_sin(p->angle)), FIX_ONE);
    int32_t sys_y = move_div(move_mul(p->orbit, fix_cos(p->angle)), FIX_ONE);
    p->orbit_year = d->year;
    p->orbit_day = d->day;
    p->orbit_hour = d->hour;
    p->orbit_minute = d->minute;
    p->orbit_second = d->second;
    p->orbit_frame = d->frame_count;
    SPACE_POS *ship = &d->ship_obj.pos;
    if (p->pos.sys_x == ship->sys_x && p->pos.sys_y == ship->sys_y) {
        ship->sys_x = sys_x;
        ship->sys_y = sys_y;
        for (int i = 0; i < DEBRIS; i++) {
            d->debris[i].pos.sys_x = sys_x;
            d->debris[i].pos.sys_y = sys_y;
        }
        if (d->enemy_present != 0) {
            d->enemy_obj.pos.sys_x = sys_x;
            d->enemy_obj.pos.sys_y = sys_y;
        }
    }
    p->pos.sys_x = sys_x;
    p->pos.sys_y = sys_y;
}

// TA-1.0.1.6 §4.6 (CP_159 C-5, D-6): 1 when w's ship is in the planet's system square and q =
// LDIV(dist_approx of the 32-bit cell offsets, divisor), less margin when above it (signed), is
// below g_dock_range_table[2] (32); else 0. GD:RL-4 (AD-8; CP_159 C-10): a planet outside 0-7,
// and a divisor of 0 where the division is reached, are FATAL_PORT; every caller passes 2.
// Original: SF3 ship_at_planet (CODE_0FC6:16EB)
int16_t ship_at_planet(World *w, int16_t planet, int32_t divisor, int32_t margin)
{
    SJ_TRACE_FN();
    const PLANET *p = move_planet(w, planet, "ship_at_planet");
    const SPACE_POS *ship = &w->dgroup.ship_obj.pos;
    if (p->pos.sys_x != ship->sys_x || p->pos.sys_y != ship->sys_y) {
        return 0;
    }
    int32_t dist =
        dist_approx(move_sub(ship->cell_x, p->pos.cell_x), move_sub(ship->cell_y, p->pos.cell_y));
    if (divisor == 0) {
        proc_fatal(FATAL_PORT, 0, "ship_at_planet");
    }
    int32_t q = move_div(dist, divisor);
    if (q > margin) {
        q = move_sub(q, margin);
    }
    return q < g_dock_range_table[DOCK_LEVEL] ? 1 : 0;
}

// TA-1.0.1.6 §4.6 (CP_159 C-6, D-7): 1 when w's ship is in the planet's system square and cell
// (0, 0) of it, at (-cell_x, -cell_y) from the ship (the planet's own cells are not read), lies in
// this step's path: rotated into the heading (a = 400h - heading; x' = LXRSH(dx cos a + dy sin a,
// 12), y' = LXRSH(dy cos a - dx sin a, 12), 32-bit products and sums; heading 0 unrotated),
// -17 < x' < 17 (g_dock_range_table[2] SAR 1, + 1) and 0 < y' < speed. FATAL_PORT for a planet
// outside 0-7.
// Original: SF3 planet_in_jam_path (CODE_0FC6:24B5)
int16_t planet_in_jam_path(World *w, int16_t planet)
{
    SJ_TRACE_FN();
    const PLANET *p = move_planet(w, planet, "planet_in_jam_path");
    const SPACE_OBJECT *ship = &w->dgroup.ship_obj;
    if (p->pos.sys_x != ship->pos.sys_x || p->pos.sys_y != ship->pos.sys_y) {
        return 0;
    }
    int32_t x = move_s32(0u - (uint32_t)ship->pos.cell_x);
    int32_t y = move_s32(0u - (uint32_t)ship->pos.cell_y);
    if (ship->heading != 0) {
        int16_t a = move_s16((uint16_t)(ANGLE_FULL - (uint16_t)ship->heading));
        int32_t c = fix_cos(a);
        int32_t s = fix_sin(a);
        int32_t xr = move_sar12(move_add(move_mul(x, c), move_mul(y, s)));
        int32_t yr = move_sar12(move_sub(move_mul(y, c), move_mul(x, s)));
        x = xr;
        y = yr;
    }
    int32_t half = g_dock_range_table[DOCK_LEVEL] / 2;
    return (x > -half - 1 && x < half + 1 && y > 0 && y < ship->speed) ? 1 : 0;
}

// The 32-bit wrapped distance isqrt_long(dy^2 + dx^2), as a signed long.
static int32_t move_dist(uint32_t dx, uint32_t dy)
{
    return move_s32(isqrt_long(dy * dy + dx * dx));
}

// TA-1.0.1.6 §4.6 (CP_159 C-7, D-8): w's collisions, collision 0 and 1 returned first. The enemy
// (enemy_present, the same sys, cells near on both axes) nearer than range in the common frame:
// collision 1, 0 returned. Each debris below debris_max (the byte) with view, speed, a size above
// min_size (signed), our sys and cells: active = its distance below 4500; nearer than range (SAR 1
// above 500): collision 2, collision_debris its index, 0 returned, the walk ends. A planet below
// planet_count with ship_at_planet(i, 2, 0): collision 3, 0 returned. A later finding overrides.
// GD:RL-4 (AD-8; CP_159 C-10): a debris walk past the 12 records is FATAL_PORT at that read.
// Original: SF3 ship_collision_test (CODE_0BC5:06E8)
int16_t ship_collision_test(World *w, int32_t range, int16_t min_size)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &w->dgroup;
    SF3_GAME *g = &w->game;
    const SPACE_POS *ship = &d->ship_obj.pos;
    int16_t result = 1;
    g->collision = 0;
    const SPACE_POS *enemy = &d->enemy_obj.pos;
    if (d->enemy_present != 0 && enemy->sys_x == ship->sys_x && enemy->sys_y == ship->sys_y &&
        move_near(enemy->cell_x, ship->cell_x) && move_near(enemy->cell_y, ship->cell_y)) {
        int32_t ax = 0;
        int32_t ay = 0;
        int32_t bx = 0;
        int32_t by = 0;
        space_pos_common_frame(&d->ship_obj.pos, &d->enemy_obj.pos, &ax, &ay, &bx, &by);
        int32_t dist = move_dist((uint32_t)bx - (uint32_t)ax, (uint32_t)by - (uint32_t)ay);
        if (dist < range) {
            result = 0;
            g->collision = 1;
        }
    }
    for (int16_t i = 0; i < (int16_t)d->debris_max; i++) {
        if (i >= DEBRIS) {
            proc_fatal(FATAL_PORT, 0, "ship_collision_test");
        }
        SPACE_OBJECT *o = &d->debris[i];
        if (o->view == 0 || o->speed == 0 || o->size <= min_size || o->pos.sys_x != ship->sys_x ||
            o->pos.sys_y != ship->sys_y || o->pos.cell_x != ship->cell_x ||
            o->pos.cell_y != ship->cell_y) {
            continue;
        }
        int32_t dist = move_dist((uint32_t)o->pos.x - (uint32_t)ship->x,
                                 (uint32_t)o->pos.y - (uint32_t)ship->y);
        o->active = dist < DEBRIS_ACTIVE_RANGE ? 1 : 0;
        int32_t r = range > RANGE_HALVED_ABOVE ? range / 2 : range;
        if (dist < r) {
            result = 0;
            g->collision = 2;
            g->collision_debris = (uint8_t)i;
            break;
        }
    }
    for (int16_t i = 0; i < (int16_t)d->planet_count; i++) {
        if (ship_at_planet(w, i, DOCK_DIVISOR, 0) != 0) {
            g->collision = 3;
            return 0;
        }
    }
    return result;
}

// TA-1.0.1.6 §4.6 (CP_159 C-8, D-9): w's ship put out of the planet's orbit: x, y and the cells 0,
// the sys the planet's, the heading turned by 200h, speed 12 in mode 1, route_legs 0; stepped
// until isqrt_long(cy^2 + cx^2) is above limit = scale x 32 + extra (32-bit), then, while
// ship_at_planet(planet, 2, 0) still holds, limit + 1 and again; the heading back, speed 0, mode
// 0. FATAL_PORT for a planet outside 0-7, before any write. Callers pass a limit of 64 or 65; the
// loop ends for any limit below 25000 (CP_159 R-3).
// Original: SF3 ship_leave_planet (CODE_0BC5:3011)
void ship_leave_planet(World *w, int16_t planet, int32_t scale, int32_t extra)
{
    SJ_TRACE_FN();
    const PLANET *p = move_planet(w, planet, "ship_leave_planet");
    SPACE_OBJECT *ship = &w->dgroup.ship_obj;
    int16_t heading = ship->heading;
    ship->pos.x = 0;
    ship->pos.y = 0;
    ship->pos.cell_x = 0;
    ship->pos.cell_y = 0;
    ship->pos.sys_x = p->pos.sys_x;
    ship->pos.sys_y = p->pos.sys_y;
    ship->speed = LEAVE_SPEED;
    ship->heading = move_s16((uint16_t)(((uint16_t)heading + ANGLE_HALF) & ANGLE_MASK));
    ship->spelljamming = MODE_CELLS;
    int32_t limit = move_add(move_mul(scale, g_dock_range_table[DOCK_LEVEL]), extra);
    w->dgroup.route_legs = 0;
    for (;;) {
        int32_t dist = 0;
        do {
            space_object_move(ship);
            dist = move_dist((uint32_t)ship->pos.cell_x, (uint32_t)ship->pos.cell_y);
        } while (dist <= limit);
        if (ship_at_planet(w, planet, DOCK_DIVISOR, 0) == 0) {
            break;
        }
        limit = move_add(limit, 1);
    }
    ship->heading = heading;
    ship->speed = 0;
    ship->spelljamming = MODE_STEP;
}

// TA-1.0.1.6 §4.6 (CP_159 C-9, D-10): our helm without turn input: w's helm_frame = frame_count
// (32-bit), s's turn_rate 1.
// Original: SF3 helm_idle (CODE_0BC5:122E)
void helm_idle(World *w, Sf3SceneState *s)
{
    SJ_TRACE_FN();
    w->game.helm_frame = w->dgroup.frame_count;
    s->turn_rate = 1;
}
