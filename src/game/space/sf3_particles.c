// [DR-1.0.1 #163] game/space: the view's particles (TA-1.0.1.6 §4.1, §4.2, §4.6, AD-1, AD-6, AD-8;
// GD-1.0.1 RL-1, RL-4, RL-8; IP-1.0.1.6 §1; coding plan CP_163 C-1 to C-7, C-11, D-1, D-3): the
// dust (space_dust_update, space_dust_draw), the spelljamming streaks (jam_streaks_update,
// jam_streaks_draw) and the debris (debris_spawn, debris_drift_update, debris_bounce_update); the
// five updates are rule functions of TA-1.0.1.6 §4.6, the two drawers read the globals. No table:
// the streaks' directions are a switch. SJ_decomp src/sf3/CODE_09FC.c, CODE_0BC5.c and SF3's
// disassembly (linear 1A478-1B0B2, 1B80E-1BC85, 1C88E-1CA5D); docs/game/sf3-navigation.md "The
// view's effects", "Quirks"; docs/game/sf3-combat.md "Collisions".
// [DR-1.0.1 #164] shot_impacts_update (TA-1.0.1.6 §4.6, §12 seam 3, AD-8; GD-1.0.1 RL-1, RL-4,
// PD-69, §13; IP-1.0.1.6 §1; coding plan CP_164 C-1 to C-7, D-1, D-2): SJ_decomp src/sf3/
// CODE_0FC6.c and SF3's disassembly (linear 23E6E-24797, the jump tables at 24798 and 247A0);
// docs/game/sf3-combat.md "Shot impacts", "Quirks".
#include "game/space/space.h"
#include "space_internal.h"

#include "audio/audio.h"
#include "engine/draw/draw.h"
#include "engine/gui/gui.h"
#include "engine/proc/proc.h"
#include "engine/text/text.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// The records (C-1 to C-7): 30 dust, 20 streaks, 12 debris; the state a started dust or streak
// takes; Borland's rand range.
enum { DUST = 30, STREAKS = 20, DEBRIS = 12, PARTICLE_STARTED = 7, RAND_RANGE = 0x8000 };

// The view directions (ship_obj.view): ahead, to starboard, back, to port.
enum { VIEW_AHEAD = 0, VIEW_STARBOARD = 0x100, VIEW_BACK = 0x200, VIEW_PORT = 0x300 };

// The dust (C-1, C-2): the shift's limit; the start's chance (1 in 20), its colours (26h + 0-9),
// the sign's split (below 50 of 100), the step's size (1 + 0-2), the reroll's split (below 6 of
// 10); the outward push (3 + 0-19 steps); the side start's rows (0-135 less 68); the view's half
// width and height (80, 68), the drawn area's (79, 67), the inward flow's centre (20 x 17); the
// screen's centre of the dust (57h, 4Ah).
enum {
    DUST_SHIFT_MAX = 79,
    DUST_CHANCE = 20,
    DUST_COLORS = 10,
    DUST_COLOR = 0x26,
    SIGN_ROLLS = 100,
    SIGN_PLUS = 50,
    STEP_ROLLS = 3,
    REROLL_ROLLS = 10,
    REROLL_DY = 6,
    PUSH_ROLLS = 20,
    PUSH_MIN = 3,
    ROW_ROLLS = 136,
    HALF_W = 80,
    HALF_H = 68,
    DRAWN_W = 79,
    DRAWN_H = 67,
    CENTRE_W = 20,
    CENTRE_H = 17,
    DUST_SCREEN_X = 0x57,
    DUST_SCREEN_Y = 0x4A
};

// The streaks (C-3, C-4): the start's chance (below 7 of 10), the 8 directions, the long axis' step
// (1 + 0-4), the start at 3 steps, the length's roll (always 0), the colours (20h + 0-15); the
// screen's centre of the streaks (58h, 4Bh).
enum {
    STREAK_ROLLS = 10,
    STREAK_START = 7,
    DIRECTIONS = 8,
    LONG_ROLLS = 5,
    START_STEPS = 3,
    LEN_ROLLS = 1,
    STREAK_COLORS = 16,
    STREAK_COLOR = 0x20,
    STREAK_SCREEN_X = 0x58,
    STREAK_SCREEN_Y = 0x4B
};

// The debris (C-5 to C-7): the size (600 + 0-589, in a field 1105 + 0-499), the frames (0-9), the
// drift's bands of 100 (up to 10, 35, 60, 80), the turn's side offset (55 + 0-44), the heading
// about opposite (1ECh + 0-39), the speed (8 + 0-19); the drift's period (|drift| + 20) and the
// alt's limit (68); the bounce's drift difference (7), distance (39) and turn (45 + 0-44); the
// angle mask.
enum {
    SIZE_ROLLS = 590,
    SIZE_MIN = 600,
    FIELD_SIZE_ROLLS = 500,
    FIELD_SIZE_MIN = 1105,
    FRAME_ROLLS = 10,
    DRIFT_ROLLS = 100,
    DRIFT_NONE = 10,
    DRIFT_DOWN = 35,
    DRIFT_UP = 60,
    DRIFT_DOWN_FAST = 80,
    TURN_ROLLS = 45,
    TURN_MIN = 55,
    HEADING_ROLLS = 40,
    HEADING_BACK = 0x1EC,
    SPEED_ROLLS = 20,
    SPEED_MIN = 8,
    DRIFT_PERIOD = 20,
    ALT_MAX = 68,
    BOUNCE_DRIFT = 7,
    BOUNCE_DIST = 39,
    BOUNCE_ROLLS = 45,
    BOUNCE_MIN = 45,
    ANGLE_MASK = 0x3FF
};

_Static_assert(sizeof g_world.dgroup.space_dust / sizeof g_world.dgroup.space_dust[0] == DUST,
               "1CA6");
_Static_assert(sizeof g_world.dgroup.jam_streaks / sizeof g_world.dgroup.jam_streaks[0] == STREAKS,
               "1E68");
_Static_assert(sizeof g_world.dgroup.debris / sizeof g_world.dgroup.debris[0] == DEBRIS, "034A");

// The 16- and 32-bit wraps the original's registers make, without an implementation-defined
// conversion (CODE_GUIDELINE; as sf3_move.c's).
static int16_t particle_s16(int32_t v)
{
    uint16_t u = (uint16_t)(uint32_t)v;
    return u < 0x8000u ? (int16_t)u : (int16_t)((int32_t)u - 0x10000);
}

static int32_t particle_s32(uint32_t v) { return v < 0x80000000u ? (int32_t)v : -(int32_t)~v - 1; }

// A 16-bit |v| as the original's CWD/XOR/SUB gives it: 8000h stays -8000h.
static int16_t particle_abs16(int16_t v) { return v < 0 ? particle_s16(-(int32_t)v) : v; }

// A roll of 0 to k - 1 from a draw: (int16)(r * k / 8000h), the original's long arithmetic.
static int16_t particle_scale(int16_t r, int32_t k)
{
    return (int16_t)((int32_t)r * k / RAND_RANGE);
}

// Every draw is written in the rule function's own body, so that a trace build's rand.tsv names it
// (TA-1.0.1.1 §4.6: the caller's __func__; brand.h).
#define PARTICLE_ROLL(k) particle_scale(brand_rand(rng), (k))

// A dust step: + (1 + 0-2) below 50 of 100, else - (1 + 0-2); two draws, in the body that expands
// it.
#define DUST_STEP()                                                                                \
    (PARTICLE_ROLL(SIGN_ROLLS) < SIGN_PLUS ? (int16_t)(1 + PARTICLE_ROLL(STEP_ROLLS))              \
                                           : (int16_t)-(1 + PARTICLE_ROLL(STEP_ROLLS)))

// GD:RL-4 (AD-8; C-11, D-3): a read past the 12 debris, which the shipped game never makes
// (debris_max is only 0, 4 or 12), is FATAL_PORT with the reading function's name.
// [DR-1.0.1 #164] So is shot_impacts_update's read or write past one of its arrays (CP_164 C-6,
// D-2): each guard states why the shipped game never reaches it.
static _Noreturn void particle_fault(const char *name) { proc_fatal(FATAL_PORT, 0, name); }

// C-1: an active dust particle's move. Looking ahead or back by -(dx, dy) inward, +(dx, dy)
// outward; looking to a side x alone by |dx| (inward: to starboard -, else +; outward the other
// way). 16-bit sums.
static void dust_move(SPACE_DUST *p, int16_t view, int16_t outward)
{
    if (view == VIEW_AHEAD || view == VIEW_BACK) {
        if (outward == 0) {
            p->x = particle_s16((int32_t)p->x - p->dx);
            p->y = particle_s16((int32_t)p->y - p->dy);
        } else {
            p->x = particle_s16((int32_t)p->x + p->dx);
            p->y = particle_s16((int32_t)p->y + p->dy);
        }
        return;
    }
    int16_t a = particle_abs16(p->dx);
    bool minus = outward == 0 ? view == VIEW_STARBOARD : view != VIEW_STARBOARD;
    p->x = particle_s16(minus ? (int32_t)p->x - a : (int32_t)p->x + a);
}

// C-1: inward, the started particle walked out along (dx, dy) while x + shift and y stay inside
// the view's 80 x 68, then one step back. 16-bit sums.
static void dust_walk_out(SPACE_DUST *p, int16_t shift)
{
    for (;;) {
        int16_t c = particle_s16((int32_t)p->x + shift);
        if (!(c > -HALF_W && c < HALF_W && p->y > -HALF_H && p->y < HALF_H)) {
            break;
        }
        p->x = particle_s16((int32_t)p->x + p->dx);
        p->y = particle_s16((int32_t)p->y + p->dy);
    }
    p->x = particle_s16((int32_t)p->x - p->dx);
    p->y = particle_s16((int32_t)p->y - p->dy);
}

// TA-1.0.1.6 §4.6 (CP_163 C-1, D-1): the dust's step. w's dust_shift moves toward the sign of s's
// dust_drift_input (> 0 up to 79, < 0 down to -79, 0 one toward 0); s's dust_outward from w's ship:
// a positive speed sets it to 0 looking back, else 1; a negative speed 1 looking back, else 0;
// speed 0 keeps it. Then each of dust's 30: a free one with w's last_speed nonzero and a chance
// roll of 0 of 20 starts (colour 26h + 0-9, +0Ah = +0Ch, active 7, dx = x and dy = y each a
// DUST_STEP, dx = dy rerolling dy below 6 of 10, else dx); looking ahead or back it is then walked
// out (inward) or pushed (3 + 0-19) x (dx, dy) (outward); looking to a side it starts at row
// 0-135 less 68 at the side edge less |dx|. x and y start at dx and dy (the disassembly at
// 1A6A4 and 1A72B; sf3-navigation.md's "restarts from its last position" is not the original's:
// GD:RL-1). An active one moves (dust_move). 0, 1, 6 or more draws a particle.
// Original: SF3 space_dust_update (CODE_09FC:0488)
void space_dust_update(World *w, Sf3SceneState *s, SPACE_DUST *dust, BorlandRand *rng)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &w->dgroup;
    if (s->dust_drift_input > 0) {
        if (d->dust_shift < DUST_SHIFT_MAX) {
            d->dust_shift = (int16_t)(d->dust_shift + 1);
        }
    } else if (s->dust_drift_input < 0) {
        if (d->dust_shift > -DUST_SHIFT_MAX) {
            d->dust_shift = (int16_t)(d->dust_shift - 1);
        }
    } else if (d->dust_shift > 0) {
        d->dust_shift = (int16_t)(d->dust_shift - 1);
    } else if (d->dust_shift < 0) {
        d->dust_shift = (int16_t)(d->dust_shift + 1);
    }
    int16_t view = d->ship_obj.view;
    if (d->ship_obj.speed > 0) {
        s->dust_outward = view == VIEW_BACK ? 0 : 1;
    } else if (d->ship_obj.speed < 0) {
        s->dust_outward = view == VIEW_BACK ? 1 : 0;
    }
    bool ahead_back = view == VIEW_AHEAD || view == VIEW_BACK;
    for (int i = 0; i < DUST; i++) {
        SPACE_DUST *p = &dust[i];
        if (p->active != 0) {
            dust_move(p, view, s->dust_outward);
            continue;
        }
        if (d->last_speed == 0 || PARTICLE_ROLL(DUST_CHANCE) >= 1) {
            continue;
        }
        p->color = (uint8_t)(DUST_COLOR + PARTICLE_ROLL(DUST_COLORS));
        p->unknown_0a = p->unknown_0c;
        p->active = PARTICLE_STARTED;
        int16_t v = DUST_STEP();
        p->dx = v;
        p->x = v;
        v = DUST_STEP();
        p->dy = v;
        p->y = v;
        if (p->dx == p->dy) {
            if (PARTICLE_ROLL(REROLL_ROLLS) < REROLL_DY) {
                v = DUST_STEP();
                p->dy = v;
                p->y = v;
            } else {
                v = DUST_STEP();
                p->dx = v;
                p->x = v;
            }
        }
        if (ahead_back) {
            if (s->dust_outward == 0) {
                dust_walk_out(p, d->dust_shift);
            } else {
                int16_t k = (int16_t)(PUSH_MIN + PARTICLE_ROLL(PUSH_ROLLS));
                p->x = particle_s16((int32_t)p->x + particle_s16((int32_t)p->dx * k));
                k = (int16_t)(PUSH_MIN + PARTICLE_ROLL(PUSH_ROLLS));
                p->y = particle_s16((int32_t)p->y + particle_s16((int32_t)p->dy * k));
            }
        } else {
            p->y = (int16_t)(PARTICLE_ROLL(ROW_ROLLS) - HALF_H);
            int16_t a = particle_abs16(p->dx);
            bool port_edge = s->dust_outward == 0 ? view == VIEW_PORT : view != VIEW_PORT;
            p->x = particle_s16(port_edge ? (int32_t)a - HALF_W : (int32_t)HALF_W - a);
        }
    }
}

// TA-1.0.1.6 §4.6 (CP_163 C-2, D-1): the dust drawn (not a rule function: g_sf3's dust_outward,
// g_world's view and shift). Per record: inward looking ahead or back within 20 x 17 of the centre
// (x, y; signed, exclusive) it and g_world's space_dust record of the same index go free; then
// c = x + shift (16-bit) beyond 79 or y beyond 67 frees both; still active, the pixel at
// (57h + c, 4Ah - y) in its colour.
// Original: SF3 space_dust_draw (CODE_09FC:0A91)
void space_dust_draw(SPACE_DUST *dust)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &g_world.dgroup;
    int16_t view = d->ship_obj.view;
    bool inward = g_sf3.dust_outward == 0 && (view == VIEW_AHEAD || view == VIEW_BACK);
    for (int i = 0; i < DUST; i++) {
        SPACE_DUST *p = &dust[i];
        int16_t x = p->x;
        if (inward && x > -CENTRE_W && x < CENTRE_W && p->y > -CENTRE_H && p->y < CENTRE_H) {
            p->active = 0;
            d->space_dust[i].active = 0;
        }
        int16_t c = particle_s16((int32_t)x + d->dust_shift);
        if (c < -DRAWN_W || c > DRAWN_W || p->y < -DRAWN_H || p->y > DRAWN_H) {
            p->active = 0;
            d->space_dust[i].active = 0;
        }
        if (p->active != 0) {
            gfx_set_color(p->color);
            gfx_put_pixel(particle_s16((int32_t)c + DUST_SCREEN_X),
                          particle_s16((int32_t)DUST_SCREEN_Y - p->y));
        }
    }
}

// TA-1.0.1.6 §4.6 (CP_163 C-3, D-1): w's 20 streaks' step. A free one starts below 7 of 10: a
// direction 0-7 (the switch's default is dead), m = 1 + 0-4, (dx, dy) = 0 (1, m), 1 (m, 1),
// 2 (m, -1), 3 (1, -m), 4 (-1, -m), 5 (-m, -1), 6 (-m, 1), 7 (-1, m); x = 3dx, y = 3dy; len the
// roll r / 8000h (always 0); colour 20h + 0-15; active 7: 5 draws, a miss 1. An active one: on an
// odd frame_count len + 1; x += dx, y += dy; beyond 80 or 68 it goes free. 16-bit sums.
// Original: SF3 jam_streaks_update (CODE_09FC:0BC6)
void jam_streaks_update(World *w, BorlandRand *rng)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &w->dgroup;
    for (int i = 0; i < STREAKS; i++) {
        JAM_STREAK *p = &d->jam_streaks[i];
        if (p->active != 0) {
            if ((d->frame_count & 1u) != 0u) {
                p->len = particle_s16((int32_t)p->len + 1);
            }
            p->x = particle_s16((int32_t)p->x + p->dx);
            p->y = particle_s16((int32_t)p->y + p->dy);
            if (p->x < -HALF_W || p->x > HALF_W || p->y < -HALF_H || p->y > HALF_H) {
                p->active = 0;
            }
            continue;
        }
        if (PARTICLE_ROLL(STREAK_ROLLS) >= STREAK_START) {
            continue;
        }
        switch ((uint16_t)PARTICLE_ROLL(DIRECTIONS)) {
        case 0:
            p->dy = (int16_t)(1 + PARTICLE_ROLL(LONG_ROLLS));
            p->dx = 1;
            break;
        case 1:
            p->dx = (int16_t)(1 + PARTICLE_ROLL(LONG_ROLLS));
            p->dy = 1;
            break;
        case 2:
            p->dx = (int16_t)(1 + PARTICLE_ROLL(LONG_ROLLS));
            p->dy = -1;
            break;
        case 3:
            p->dy = (int16_t)-(1 + PARTICLE_ROLL(LONG_ROLLS));
            p->dx = 1;
            break;
        case 4:
            p->dy = (int16_t)-(1 + PARTICLE_ROLL(LONG_ROLLS));
            p->dx = -1;
            break;
        case 5:
            p->dx = (int16_t)-(1 + PARTICLE_ROLL(LONG_ROLLS));
            p->dy = -1;
            break;
        case 6:
            p->dx = (int16_t)-(1 + PARTICLE_ROLL(LONG_ROLLS));
            p->dy = 1;
            break;
        case 7:
            p->dy = (int16_t)(1 + PARTICLE_ROLL(LONG_ROLLS));
            p->dx = -1;
            break;
        default:
            break;
        }
        p->x = particle_s16((int32_t)p->dx * START_STEPS);
        p->y = particle_s16((int32_t)p->dy * START_STEPS);
        p->len = PARTICLE_ROLL(LEN_ROLLS);
        p->color = (int16_t)(STREAK_COLOR + PARTICLE_ROLL(STREAK_COLORS));
        p->active = PARTICLE_STARTED;
    }
}

// TA-1.0.1.6 §4.6 (CP_163 C-4, D-1): g_world's active streaks drawn, each in its colour from
// (58h + x, 4Bh - y) to (58h + x + len dx, 4Bh - (y + len dy)) (16-bit), clip_line_rect to
// g_view_rect: wholly outside the streak goes free, else gfx_line.
// Original: SF3 jam_streaks_draw (CODE_09FC:0FAB)
void jam_streaks_draw(void)
{
    SJ_TRACE_FN();
    for (int i = 0; i < STREAKS; i++) {
        JAM_STREAK *p = &g_world.dgroup.jam_streaks[i];
        if (p->active == 0) {
            continue;
        }
        gfx_set_color(p->color);
        int16_t x1 = particle_s16((int32_t)p->x + STREAK_SCREEN_X);
        int16_t x2 =
            particle_s16((int32_t)p->x + particle_s16((int32_t)p->len * p->dx) + STREAK_SCREEN_X);
        int16_t y1 = particle_s16((int32_t)STREAK_SCREEN_Y - p->y);
        int16_t y2 =
            particle_s16((int32_t)STREAK_SCREEN_Y -
                         particle_s16((int32_t)p->y + particle_s16((int32_t)p->len * p->dy)));
        if (clip_line_rect(&x1, &y1, &x2, &y2, &g_view_rect) == 0) {
            p->active = 0;
        } else {
            gfx_line(x1, y1, x2, y2);
        }
    }
}

// TA-1.0.1.6 §4.6 (CP_163 C-5, C-11, D-1, D-3): a debris into w's first slot below debris_max
// (zero-extended) whose view is 0; none, nothing and no draw. The slot zeroed, then view 1, the
// ship's cells and sys; size 600 + 0-589 (in_asteroid_field: 1105 + 0-499); alt 0, kind 1, frame
// 0-9; unknown_24 by 0-99: up to 10 0, 35 -1, 60 1, 80 -2, else 2; the direction the ship's
// heading, turning (turn_input > 0) (heading + 55 + 0-44) & 3FFh, (< 0) (heading - 55 - 0-44) &
// 3FFh; x, y the ship's + the sign-extended fix_mul(fix_sin / fix_cos(direction), dist) (32-bit);
// heading the ship's + 1ECh + 0-39 (16-bit, unmasked: sf3-navigation.md's quirk); speed 8 + 0-19;
// space_object_move once. 5 draws, 6 turning. The original's memcpy of the slot onto itself is a
// no-op. GD:RL-4 (AD-8): the walk reaching index 12 below debris_max is FATAL_PORT before the read.
// Original: SF3 debris_spawn (CODE_09FC:181E)
void debris_spawn(World *w, int16_t dist, BorlandRand *rng)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &w->dgroup;
    int16_t max = d->debris_max;
    int16_t i = 0;
    for (;;) {
        if (i >= max) {
            return;
        }
        if (i >= DEBRIS) {
            particle_fault("debris_spawn");
        }
        if (d->debris[i].view == 0) {
            break;
        }
        i = (int16_t)(i + 1);
    }
    SPACE_OBJECT *o = &d->debris[i];
    const SPACE_OBJECT *ship = &d->ship_obj;
    memset(o, 0, sizeof *o);
    o->view = 1;
    o->pos.cell_x = ship->pos.cell_x;
    o->pos.cell_y = ship->pos.cell_y;
    o->pos.sys_x = ship->pos.sys_x;
    o->pos.sys_y = ship->pos.sys_y;
    if (d->in_asteroid_field == 0) {
        o->size = (int16_t)(SIZE_MIN + PARTICLE_ROLL(SIZE_ROLLS));
    } else {
        o->size = (int16_t)(FIELD_SIZE_MIN + PARTICLE_ROLL(FIELD_SIZE_ROLLS));
    }
    o->alt = 0;
    o->kind = 1;
    o->frame = PARTICLE_ROLL(FRAME_ROLLS);
    int16_t r = PARTICLE_ROLL(DRIFT_ROLLS);
    if (r <= DRIFT_NONE) {
        o->unknown_24 = 0;
    } else if (r <= DRIFT_DOWN) {
        o->unknown_24 = -1;
    } else if (r <= DRIFT_UP) {
        o->unknown_24 = 1;
    } else if (r <= DRIFT_DOWN_FAST) {
        o->unknown_24 = -2;
    } else {
        o->unknown_24 = 2;
    }
    int16_t heading = ship->heading;
    int16_t dir = heading;
    if (d->turn_input > 0) {
        dir = (int16_t)(((uint16_t)heading + (uint16_t)PARTICLE_ROLL(TURN_ROLLS) + TURN_MIN) &
                        ANGLE_MASK);
    } else if (d->turn_input < 0) {
        dir = (int16_t)(((uint16_t)heading - (uint16_t)(PARTICLE_ROLL(TURN_ROLLS) + TURN_MIN)) &
                        ANGLE_MASK);
    }
    o->pos.x = particle_s32((uint32_t)ship->pos.x + (uint32_t)(int32_t)fix_mul(fix_sin(dir), dist));
    o->pos.y = particle_s32((uint32_t)ship->pos.y + (uint32_t)(int32_t)fix_mul(fix_cos(dir), dist));
    o->heading = particle_s16((int32_t)ship->heading + PARTICLE_ROLL(HEADING_ROLLS) + HEADING_BACK);
    o->speed = (int16_t)(SPEED_MIN + PARTICLE_ROLL(SPEED_ROLLS));
    space_object_move(o);
}

// TA-1.0.1.6 §4.6 (CP_163 C-6, D-1): each of w's 12 debris with view and speed nonzero:
// space_object_move; then when frame_count % (uint32)(int32)(int16)(|unknown_24| + 20) is 0 (the
// 16-bit abs, the divisor sign-extended, the modulo unsigned: never 0), looking ahead alt +=
// unknown_24, back alt -= unknown_24, else neither; and then a 16-bit |alt| above 68 (signed:
// -32768 stays) sets view 0. No draw.
// Original: SF3 debris_drift_update (CODE_09FC:1BB2)
void debris_drift_update(World *w)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &w->dgroup;
    for (int i = 0; i < DEBRIS; i++) {
        SPACE_OBJECT *o = &d->debris[i];
        if (o->view == 0 || o->speed == 0) {
            continue;
        }
        space_object_move(o);
        int16_t drift = o->unknown_24;
        uint32_t period =
            (uint32_t)(int32_t)particle_s16((int32_t)particle_abs16(drift) + DRIFT_PERIOD);
        if (d->frame_count % period != 0u) {
            continue;
        }
        if (d->ship_obj.view == VIEW_AHEAD) {
            o->alt = particle_s16((int32_t)o->alt + drift);
        } else if (d->ship_obj.view == VIEW_BACK) {
            o->alt = particle_s16((int32_t)o->alt - drift);
        }
        if (particle_abs16(o->alt) > ALT_MAX) {
            o->view = 0;
        }
    }
}

// The 32-bit wrapped distance isqrt_long(dy^2 + dx^2) of a's and b's x, y (their cells not read),
// as a signed long.
static int32_t debris_dist(const SPACE_OBJECT *a, const SPACE_OBJECT *b)
{
    uint32_t dx = (uint32_t)a->pos.x - (uint32_t)b->pos.x;
    uint32_t dy = (uint32_t)a->pos.y - (uint32_t)b->pos.y;
    return particle_s32(isqrt_long(dy * dy + dx * dx));
}

// TA-1.0.1.6 §4.6 (CP_163 C-7, C-11, D-1, D-3): w's debris against each other. Each i below
// debris_max (zero-extended) with view and active nonzero takes the first j > i below debris_max
// with view and speed nonzero, a 16-bit |unknown_24 i - unknown_24 j| up to 7 (signed: 8000h is
// near) and debris_dist below 40: heading i += 45 + 0-44, heading j -= 45 + 0-44, both & 3FFh;
// then the next i. 2 draws a bounce. GD:RL-4 (AD-8): a debris_max above 12, whose outer walk the
// original always took through index 12, is FATAL_PORT at entry.
// Original: SF3 debris_bounce_update (CODE_0BC5:0BFE)
void debris_bounce_update(World *w, BorlandRand *rng)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &w->dgroup;
    int16_t max = d->debris_max;
    if (max > DEBRIS) {
        particle_fault("debris_bounce_update");
    }
    for (int16_t i = 0; i < max; i++) {
        SPACE_OBJECT *a = &d->debris[i];
        if (a->view == 0 || a->active == 0) {
            continue;
        }
        for (int16_t j = (int16_t)(i + 1); j < max; j++) {
            SPACE_OBJECT *b = &d->debris[j];
            if (b->view == 0 || b->speed == 0 ||
                particle_abs16(particle_s16((int32_t)a->unknown_24 - b->unknown_24)) >
                    BOUNCE_DRIFT ||
                debris_dist(a, b) > BOUNCE_DIST) {
                continue;
            }
            a->heading =
                particle_s16((int32_t)a->heading + PARTICLE_ROLL(BOUNCE_ROLLS) + BOUNCE_MIN);
            b->heading =
                particle_s16((int32_t)b->heading - (PARTICLE_ROLL(BOUNCE_ROLLS) + BOUNCE_MIN));
            a->heading = (int16_t)((uint16_t)a->heading & ANGLE_MASK);
            b->heading = (int16_t)((uint16_t)b->heading & ANGLE_MASK);
            break;
        }
    }
}

// [DR-1.0.1 #164] The shot impacts (CP_164 C-1 to C-4, D-1): the records (10 shots a side, 25 small
// arms, 10 effects, 10 weapons and slots a side, 120 crew hit points, 10 officers); the radius'
// minimum at difficulty 0 (60); the citadel's kind (6); the flash (kind 4, size 2000, mirrored by
// 0-1, alt + 0-9 - 5 within 750, x and y + 0-(r - 1) - r / 2); the crew hit (below 15 of 20), the
// rigging hit (below 70 of 100); the netting (use bit 5, a damage above 3, options bit 3); sound 5
// at 6000, 6001; the lines' colours (0Eh, 7) and the netting line's tail for our ship (from byte 6:
// "NETTING DESTROYED!"); the slots' target modes.
enum {
    SHOTS = 10,
    SMALL_ARMS = 25,
    EFFECTS = 10,
    WEAPONS = 10,
    CREW_SLOTS = 120,
    OFFICERS = 10,
    RADIUS_MIN = 60,
    KIND_CITADEL = 6,
    FLASH_KIND = 4,
    FLASH_SIZE = 2000,
    MIRROR_ROLLS = 2,
    FLASH_NEAR = 750,
    ALT_ROLLS = 10,
    ALT_LESS = 5,
    CREW_ROLLS = 20,
    CREW_HIT = 15,
    RIGGING_ROLLS = 100,
    RIGGING_HIT = 70,
    NETTING_USE = 0x20,
    NETTING_DAMAGE = 3,
    NETTING_OPTION = 0x08,
    SOUND_HIT = 5,
    SOUND_VOLUME = 6000,
    SOUND_PAN = 6001,
    COLOR_CITADEL = 0x0E,
    COLOR_ENEMY_NETTING = 7,
    COLOR_OUR_NETTING = 0x0E,
    NETTING_TAIL = 6,
    MODE_HULL = 0,
    MODE_CREW = 1,
    MODE_RIGGING = 2,
    MODE_WEAPONS = 3
};

_Static_assert(sizeof g_world.dgroup.shots / sizeof g_world.dgroup.shots[0] == SHOTS, "1752");
_Static_assert(sizeof g_world.dgroup.enemy_shots / sizeof g_world.dgroup.enemy_shots[0] == SHOTS,
               "1AC2");
_Static_assert(sizeof g_world.dgroup.small_arms / sizeof g_world.dgroup.small_arms[0] == SMALL_ARMS,
               "104A");
_Static_assert(sizeof g_world.dgroup.effects / sizeof g_world.dgroup.effects[0] == EFFECTS, "190A");
_Static_assert(sizeof g_world.game.weapons / sizeof g_world.game.weapons[0] == WEAPONS, "+3D2");
_Static_assert(sizeof g_world.game.enemy_weapons / sizeof g_world.game.enemy_weapons[0] == WEAPONS,
               "+AC0");
_Static_assert(sizeof g_world.game.ship.slots / sizeof g_world.game.ship.slots[0] == WEAPONS,
               "+D6");
_Static_assert(sizeof g_world.game.crew_hp / sizeof g_world.game.crew_hp[0] == CREW_SLOTS, "+1F2");
_Static_assert(sizeof g_party.crew / sizeof g_party.crew[0] == OFFICERS, "+1E");

// The enemy crew's hit points: the table's own count. [DR-1.0.1 #173] The World's table, sized for
// the full crew (GD:PD-69; TA-1.0.1.5 §4.2, AD-12).
#define ENEMY_CREW_SLOTS (sizeof g_world.enemy_crew_hp / sizeof g_world.enemy_crew_hp[0])
_Static_assert(ENEMY_CREW_SLOTS == WORLD_ENEMY_CREW_HP_SLOTS, "World.enemy_crew_hp"); // #173

// The texts only shot_impacts_update reads (CP_164 C-7): the netting line for our ship is the
// enemy's from byte 6, as the original's.
SPACE_STRING(str_citadel_immune, 39, "WEAPONS HAVE NO AFFECT ON THE CITADEL!"); /* 101B */
SPACE_STRING(str_enemy_netting_destroyed, 25, "ENEMY NETTING DESTROYED!");      /* 1002 */
_Static_assert(sizeof str_enemy_netting_destroyed > NETTING_TAIL, "1002 + 6");

// A ship's touch radius: the 16-bit width + length halved, a signed division truncating toward
// zero.
static int16_t impact_radius(const SHIP *ship)
{
    return (int16_t)(particle_s16((int32_t)ship->width + ship->length) / 2);
}

// The original's SAR 1 of a 16-bit value (rounding toward minus infinity), without an
// implementation-defined shift of a negative value.
static int16_t impact_sar1(int16_t v) { return (int16_t)(v >= 0 ? v / 2 : (v - 1) / 2); }

// A flash's jitter of x or y: (int16)(r x r1 / 8000h) - r1 SAR 1, 16-bit, sign-extended into the
// 32-bit coordinate with a wrapping sum.
static int32_t impact_jitter(int32_t at, int16_t r, int16_t r1)
{
    int16_t j = particle_s16((int32_t)particle_scale(r, r1) - impact_sar1(r1));
    return particle_s32((uint32_t)at + (uint32_t)(int32_t)j);
}

// A hit's damage d on a ship's hull: hull - d (16-bit), the hits' and the damage's first location.
static void impact_hull(SHIP *ship, uint8_t *hits, int16_t *damage, int16_t d)
{
    ship->hull = particle_s16((int32_t)ship->hull - d);
    hits[MODE_HULL] = (uint8_t)(hits[MODE_HULL] + 1u);
    damage[MODE_HULL] = particle_s16((int32_t)damage[MODE_HULL] + d);
}

// The weapons mode's limits for a weapon of durability dur hit by d: v = (int16)(dur - d); below 1
// its charges go, and below -2 x limit_dur (16-bit) it is destroyed.
static int16_t impact_wear(uint8_t dur, int16_t d) { return particle_s16((int32_t)dur - d); }

static int16_t impact_break_limit(uint8_t limit_dur)
{
    return particle_s16((int32_t)limit_dur * -2);
}

// TA-1.0.1.6 §4.6, §12 seam 3 (CP_164 C-1 to C-6, D-1, D-2): the shots touching a ship, every
// frame. Not a rule function: it prints and plays a sound, so it reads g_world, g_party, g_prefs
// and draws from g_rand. r1 = the enemy's (width + length) / 2, 60 when g_prefs.difficulty is 0
// and r1 below 60 (signed). One flag f for the sound and the citadel line.
// Our 10 shots (C-2): a flying one (speed nonzero; its active byte never read: a deflected shot
// hits, GD §13) that space_pos_within puts within r1 of the enemy: against the citadel (kind 6)
// speed 0 and, the first time, "WEAPONS HAVE NO AFFECT ON THE CITADEL!" in 0Eh; else the sound
// once (sound on), effects[effect_next] a copy of the enemy with size 2000, kind 4, frame 0,
// active 1, unknown_24 = 0-1, within 750 (signed 32-bit enemy_dist) alt + 0-9 - 5, x and y each
// jittered (impact_jitter); speed 0; effect_next + 1, 0 above 9; w = the shot's unknown_24, d =
// dice_roll(weapons[w].damage_sm); a netting weapon (use bit 5) with d above 3 against an enemy
// with netting (options bit 3) clears it, "ENEMY NETTING DESTROYED!" in 7; then by our
// slots[w].mode (unsigned): 0 the enemy's hull; 1 below 15 of 20 dice_roll(weapons[w].damage_l)
// off enemy_crew_hp[(int16)(r x enemy_crew_count / 8000h)] (hits_dealt[1], damage_dealt[1]), else
// as 0; 2 damage_dealt[2] and hits_dealt[2] only; 3 the enemy's first slot with an item below 10:
// (int16)(durability - d) below 1 its charges 0, below -2 x durability its item and the weapon's
// id 0; then (no such slot too) hits_dealt[3], damage_dealt[3]; above 3 nothing more.
// The 25 small arms (C-3): a flying one within the enemy's (width + length) / 2 (no minimum) stops.
// The enemy's 10 shots (C-4), f cleared: a flying one within our (width + length) / 2 of our ship:
// enemy_tactic_time = frame_count, hailed 0; a deflected one (active nonzero) only stops; else the
// sound once, speed 0, w = unknown_24, d = dice_roll(OUR weapons[w].damage_sm) (GD §13); the
// enemy's netting weapon clears our netting, "NETTING DESTROYED!" in 0Eh; by enemy.slots[w].mode:
// 0 our hull; 1 below 15 of 20 d2 = dice_roll(enemy_weapons[w].damage_l), k = (int16)(r x
// g_party.encounter_crew / 8000h), below officers_alive (signed) g_party.crew[k].hp - d2,
// crew_hp[k]
// - d2, hits_dealt[1] (GD §13: not hits_taken), damage_taken[1], else as 0; 2 below 70 of 100
// damage_taken[2] and hits_taken[2], else as 0; 3 our first weapon with an id below 10: charges 0
// below 1, below -2 x the ENEMY weapon's durability at that index (GD §13) its slot's item and id
// 0, weapon_count - 1 (8-bit); hits_taken[3], damage_taken[3]; no weapon as 0.
// Not ported (C-5): the near flash's (1000 - enemy_dist) / 5, clamped and doubled into a register
// the roll overwrites unread; the walks test the index before reading item or id (same exits).
// GD:RL-4 (AD-8; C-6), FATAL_PORT "shot_impacts_update" before the read or write, each index
// tested unsigned: G-1 effect_next outside 0-9 (only this function writes it, a round robin over
// 0-9 from the World's 0, which a save keeps); G-2 our shot's weapon outside 0-9 (fire_weapons
// stores the firing weapon's index 0-9); G-3 the enemy crew index outside the table, [DR-1.0.1
// #173] g_world.enemy_crew_hp's WORLD_ENEMY_CREW_HP_SLOTS entries (GD:PD-69: the World's table
// holds the full crew the generator builds; no encounter before C8); G-4 the
// enemy shot's weapon outside 0-9 (enemy_fire_weapons stores its weapon's index 0-9); G-5 our crew
// index outside 0-119 or, below officers_alive, outside 0-9 (encounter_crew is crew_alive, at most
// 10 officers and 110 sailors by GD:PD-68; officers_alive counts the 10 officers).
// Original: SF3 shot_impacts_update (CODE_0FC6:3E6E)
void shot_impacts_update(void)
{
    SJ_TRACE_FN();
    BorlandRand *rng = &g_rand;
    WorldDgroup *d = &g_world.dgroup;
    SF3_GAME *g = &g_world.game;
    bool said = false;

    int16_t r1 = impact_radius(&g->enemy);
    if (g_prefs.difficulty == 0 && r1 < RADIUS_MIN) {
        r1 = RADIUS_MIN;
    }
    for (int i = 0; i < SHOTS; i++) {
        SPACE_OBJECT *shot = &d->shots[i];
        if (shot->speed == 0 || space_pos_within(&shot->pos, &d->enemy_obj.pos, r1) == 0) {
            continue;
        }
        if (d->enemy_obj.kind == KIND_CITADEL) {
            shot->speed = 0;
            if (!said) {
                said = true;
                textwin_print((char *)str_citadel_immune, COLOR_CITADEL);
            }
            continue;
        }
        if (!said) {
            said = true;
            if (g_prefs.sound != 0) {
                mel_sound_play(SOUND_HIT, SOUND_VOLUME, SOUND_PAN);
            }
        }
        int16_t n = d->effect_next;
        if ((uint16_t)n >= EFFECTS) {
            particle_fault("shot_impacts_update");
        }
        SPACE_OBJECT *fx = &d->effects[n];
        memcpy(fx, &d->enemy_obj, sizeof *fx);
        fx->size = FLASH_SIZE;
        fx->kind = FLASH_KIND;
        fx->frame = 0;
        fx->active = 1;
        fx->unknown_24 = PARTICLE_ROLL(MIRROR_ROLLS);
        if (d->enemy_dist < FLASH_NEAR) {
            fx->alt = particle_s16((int32_t)fx->alt + PARTICLE_ROLL(ALT_ROLLS) - ALT_LESS);
        }
        fx->pos.x = impact_jitter(fx->pos.x, brand_rand(rng), r1);
        fx->pos.y = impact_jitter(fx->pos.y, brand_rand(rng), r1);
        shot->speed = 0;
        d->effect_next = particle_s16((int32_t)d->effect_next + 1);
        if (d->effect_next > EFFECTS - 1) {
            d->effect_next = 0;
        }
        int16_t w = shot->unknown_24;
        if ((uint16_t)w >= WEAPONS) {
            particle_fault("shot_impacts_update");
        }
        int16_t dmg = dice_roll(rng, &g->weapons[w].damage_sm);
        if ((g->weapons[w].use & NETTING_USE) != 0 && dmg > NETTING_DAMAGE &&
            (g->enemy.options & NETTING_OPTION) != 0) {
            g->enemy.options = (uint8_t)(g->enemy.options & (uint8_t)~NETTING_OPTION);
            textwin_print((char *)str_enemy_netting_destroyed, COLOR_ENEMY_NETTING);
        }
        switch (g->ship.slots[w].mode) {
        case MODE_HULL:
            impact_hull(&g->enemy, g->hits_dealt, g->damage_dealt, dmg);
            break;
        case MODE_CREW:
            if (PARTICLE_ROLL(CREW_ROLLS) < CREW_HIT) {
                int16_t d2 = dice_roll(rng, &g->weapons[w].damage_l);
                int16_t k = PARTICLE_ROLL(g_world.enemy_crew.enemy_crew_count);
                if ((size_t)(uint16_t)k >= ENEMY_CREW_SLOTS) {
                    particle_fault("shot_impacts_update");
                }
                g_world.enemy_crew_hp[k] = // [DR-1.0.1 #173]
                    particle_s16((int32_t)g_world.enemy_crew_hp[k] - d2);
                g->hits_dealt[MODE_CREW] = (uint8_t)(g->hits_dealt[MODE_CREW] + 1u);
                g->damage_dealt[MODE_CREW] = particle_s16((int32_t)g->damage_dealt[MODE_CREW] + d2);
            } else {
                impact_hull(&g->enemy, g->hits_dealt, g->damage_dealt, dmg);
            }
            break;
        case MODE_RIGGING:
            g->damage_dealt[MODE_RIGGING] =
                particle_s16((int32_t)g->damage_dealt[MODE_RIGGING] + dmg);
            g->hits_dealt[MODE_RIGGING] = (uint8_t)(g->hits_dealt[MODE_RIGGING] + 1u);
            break;
        case MODE_WEAPONS: {
            int j = 0;
            while (j < WEAPONS && g->enemy.slots[j].item == 0) {
                j++;
            }
            if (j < WEAPONS) {
                ITEM *it = &g->enemy_weapons[j];
                int16_t v = impact_wear(it->durability, dmg);
                if (v < 1) {
                    it->charges = 0;
                    if (v < impact_break_limit(it->durability)) {
                        g->enemy.slots[j].item = 0;
                        it->id = 0;
                    }
                }
            }
            g->hits_dealt[MODE_WEAPONS] = (uint8_t)(g->hits_dealt[MODE_WEAPONS] + 1u);
            g->damage_dealt[MODE_WEAPONS] =
                particle_s16((int32_t)g->damage_dealt[MODE_WEAPONS] + dmg);
            break;
        }
        default:
            break;
        }
    }

    int16_t r2 = impact_radius(&g->enemy);
    for (int i = 0; i < SMALL_ARMS; i++) {
        SMALL_ARMS_SHOT *shot = &d->small_arms[i];
        if (shot->speed != 0 && space_pos_within(&shot->pos, &d->enemy_obj.pos, r2) != 0) {
            shot->speed = 0;
        }
    }

    said = false;
    int16_t r3 = impact_radius(&g->ship);
    for (int i = 0; i < SHOTS; i++) {
        SPACE_OBJECT *shot = &d->enemy_shots[i];
        if (shot->speed == 0 || space_pos_within(&shot->pos, &d->ship_obj.pos, r3) == 0) {
            continue;
        }
        g->enemy_tactic_time = particle_s32(d->frame_count);
        g->hailed = 0;
        if (shot->active != 0) {
            shot->speed = 0;
            continue;
        }
        if (!said) {
            said = true;
            if (g_prefs.sound != 0) {
                mel_sound_play(SOUND_HIT, SOUND_VOLUME, SOUND_PAN);
            }
        }
        shot->speed = 0;
        int16_t w = shot->unknown_24;
        if ((uint16_t)w >= WEAPONS) {
            particle_fault("shot_impacts_update");
        }
        int16_t dmg = dice_roll(rng, &g->weapons[w].damage_sm);
        if ((g->enemy_weapons[w].use & NETTING_USE) != 0 && dmg > NETTING_DAMAGE &&
            (g->ship.options & NETTING_OPTION) != 0) {
            g->ship.options = (uint8_t)(g->ship.options & (uint8_t)~NETTING_OPTION);
            textwin_print((char *)str_enemy_netting_destroyed + NETTING_TAIL, COLOR_OUR_NETTING);
        }
        switch (g->enemy.slots[w].mode) {
        case MODE_HULL:
            impact_hull(&g->ship, g->hits_taken, g->damage_taken, dmg);
            break;
        case MODE_CREW:
            if (PARTICLE_ROLL(CREW_ROLLS) < CREW_HIT) {
                int16_t d2 = dice_roll(rng, &g->enemy_weapons[w].damage_l);
                int16_t k = PARTICLE_ROLL(g_party.encounter_crew);
                bool officer = k < g_party.officers_alive;
                if ((uint16_t)k >= CREW_SLOTS || (officer && k >= OFFICERS)) {
                    particle_fault("shot_impacts_update");
                }
                if (officer) {
                    g_party.crew[k].hp = particle_s16((int32_t)g_party.crew[k].hp - d2);
                }
                g->crew_hp[k] = particle_s16((int32_t)g->crew_hp[k] - d2);
                g->hits_dealt[MODE_CREW] = (uint8_t)(g->hits_dealt[MODE_CREW] + 1u);
                g->damage_taken[MODE_CREW] = particle_s16((int32_t)g->damage_taken[MODE_CREW] + d2);
            } else {
                impact_hull(&g->ship, g->hits_taken, g->damage_taken, dmg);
            }
            break;
        case MODE_RIGGING:
            if (PARTICLE_ROLL(RIGGING_ROLLS) < RIGGING_HIT) {
                g->damage_taken[MODE_RIGGING] =
                    particle_s16((int32_t)g->damage_taken[MODE_RIGGING] + dmg);
                g->hits_taken[MODE_RIGGING] = (uint8_t)(g->hits_taken[MODE_RIGGING] + 1u);
            } else {
                impact_hull(&g->ship, g->hits_taken, g->damage_taken, dmg);
            }
            break;
        case MODE_WEAPONS: {
            int j = 0;
            while (j < WEAPONS && g->weapons[j].id == 0) {
                j++;
            }
            if (j < WEAPONS) {
                ITEM *it = &g->weapons[j];
                int16_t v = impact_wear(it->durability, dmg);
                if (v < 1) {
                    it->charges = 0;
                    if (v < impact_break_limit(g->enemy_weapons[j].durability)) {
                        g->ship.slots[j].item = 0;
                        it->id = 0;
                        g->weapon_count = (uint8_t)(g->weapon_count - 1u);
                    }
                }
                g->hits_taken[MODE_WEAPONS] = (uint8_t)(g->hits_taken[MODE_WEAPONS] + 1u);
                g->damage_taken[MODE_WEAPONS] =
                    particle_s16((int32_t)g->damage_taken[MODE_WEAPONS] + dmg);
            } else {
                impact_hull(&g->ship, g->hits_taken, g->damage_taken, dmg);
            }
            break;
        }
        default:
            break;
        }
    }
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
