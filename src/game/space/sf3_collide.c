// [DR-1.0.1 #229] game/space: the collisions (TA-1.0.1.8 §4.1, §4.4, AD-1, AD-4, AD-17; GD-1.0.1
// RL-8, Q-15; IP-1.0.1.8 T-3.2; coding plan CP_229 D-2, D-5): enemy_debris_collide, a rule function
// on a caller's World and stream (TA-1.0.1.8 §4.4, AD-4). SJ_decomp src/sf3/CODE_0BC5.c and SF3's
// disassembly (linear 1C6E0-1C88B); docs/game/sf3-combat.md "Collisions". T-3.5 and T-3.6 add their
// functions here.
// [DR-1.0.1 #232] T-3.5 adds the touch, the air, the debris' hit and the critical effects
// (TA-1.0.1.8 §4.1, §4.4, §4.6, §12 seam 3, AD-17, AD-18, AD-21, AD-22; GD-1.0.1 RL-1, RL-4, RL-8,
// PD-76, PD-77, PD-78, PD-79, AC-30, Q-15, §13 "Ship combat"; IP-1.0.1.8 T-3.5; coding plan CP_232
// D-2 to D-6, D-8, D-10): ship_collision_resolve, air_mix_grappled, debris_hit_ship and
// ship_critical_damage, which print, so they read g_world, g_party and g_prefs and draw from
// g_rand, with the strings only they read. SF3's disassembly (linear 1E6A7-1E8AA, 20009-2091B,
// 2091C-20993, 20A0D-21106, the jump table at 21107); src/sf3/CODE_0FC6.c, CODE_0BC5.c;
// docs/game/sf3-combat.md "Collisions", "Collision results and critical effects", "Air", "Quirks".
// None draws an image (TA-1.0.1 AD-18): the shake is C6's save-buffer copy, the lines text, the
// confirm box C3's layer.
// [DR-1.0.1 #233] T-3.6 adds the wreck (TA-1.0.1.8 §4.4, AD-7, AD-17, AD-18; GD-1.0.1 PD-53, AC-32,
// RL-1, RL-4; IP-1.0.1.8 T-3.6; coding plan CP_233 D-8, D-10): enemy_destroyed_update, SF3's
// disassembly (linear 226C3-2294B); src/sf3/CODE_0FC6.c; docs/game/sf3-combat.md "The wreck". Its
// image draws with saving off (TA-1.0.1 AD-18: no save-under record), as button_panel_redraw's.
#include "game/space/space.h"
#include "space_internal.h"

#include "audio/audio.h"
// [DR-1.0.1 #233] The wreck's images (CP_233 D-8).
#include "engine/draw/draw.h"
#include "engine/gui/gui.h"
#include "engine/mem/mem.h"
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

// [DR-1.0.1 #232] Every buffer call below is bounded; the analyzer asks for Annex K's _s functions,
// which are not portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// The debris' records (12) and the damage's roll: (r x 2) / 8000h, 0 or 1, plus 1 (CP_229 F-4).
enum { DEBRIS = 12, DAMAGE_RANGE = 0x8000 };

_Static_assert(sizeof g_world.dgroup.debris / sizeof g_world.dgroup.debris[0] == DEBRIS, "034A");

// The 16- and 32-bit wraps the original's registers make, without an implementation-defined
// conversion (CODE_GUIDELINE; as sf3_view.c's).
static int16_t collide_s16(uint16_t v)
{
    return v < 0x8000u ? (int16_t)v : (int16_t)((int32_t)v - 0x10000);
}

static int32_t collide_s32(uint32_t v) { return v < 0x80000000u ? (int32_t)v : -(int32_t)~v - 1; }

static int32_t collide_sub(int32_t a, int32_t b) { return collide_s32((uint32_t)a - (uint32_t)b); }

// The original's isqrt_long of the 32-bit wrapped sum of LXMUL's squares, as a signed long (at
// most 65535).
static int32_t collide_dist(int32_t dx, int32_t dy)
{
    return collide_s32(isqrt_long((uint32_t)dx * (uint32_t)dx + (uint32_t)dy * (uint32_t)dy));
}

// TA-1.0.1.8 §4.4's rule function (CP_229 F-4, F-8): the debris against the enemy ship on w. For i
// below debris_max (zero-extended), a piece with speed and view nonzero whose sys_x, sys_y, cell_x
// and cell_y equal the enemy's (32-bit) and whose in-cell distance (isqrt_long of the wrapped
// 32-bit squares) is below range (signed 32-bit) is removed, speed and view 0; one larger than
// min_size (signed 16-bit) first costs the enemy's hull 1 + (r x 2) / 8000h on rng (16-bit): one
// draw per such piece (GD:RL-8). TA-1.0.1.8 AD-17 (c): the walk reaching index 12 still below
// debris_max is FATAL_PORT "enemy_debris_collide" before index 12 is read (game_new gives 0 or 4,
// and debris_spawn and debris_bounce_update refuse more than 12).
// Original: SF3 enemy_debris_collide (CODE_0BC5:0A50)
void enemy_debris_collide(World *w, int32_t range, int16_t min_size, BorlandRand *rng)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &w->dgroup;
    const SPACE_POS *e = &d->enemy_obj.pos;
    int max = d->debris_max;
    for (int i = 0; i < max; i++) {
        if (i >= DEBRIS) {
            proc_fatal(FATAL_PORT, 0, "enemy_debris_collide");
        }
        SPACE_OBJECT *p = &d->debris[i];
        if (p->speed == 0 || p->view == 0 || p->pos.sys_x != e->sys_x || p->pos.sys_y != e->sys_y ||
            p->pos.cell_x != e->cell_x || p->pos.cell_y != e->cell_y) {
            continue;
        }
        int32_t dist = collide_dist(collide_sub(p->pos.x, e->x), collide_sub(p->pos.y, e->y));
        if (dist >= range) {
            continue;
        }
        if (p->size > min_size) {
            int16_t r = brand_rand(rng);
            int16_t loss = (int16_t)((int32_t)r * 2 / DAMAGE_RANGE + 1);
            w->game.enemy.hull =
                collide_s16((uint16_t)((uint16_t)w->game.enemy.hull - (uint16_t)loss));
        }
        p->speed = 0;
        p->view = 0;
    }
}

// ================================================================== [DR-1.0.1 #232] T-3.5

// [DR-1.0.1 #232] The four's strings (GLOBALS.tsv; SF3.bin), this file their only text reader
// (CP_232 D-2; CODE_289C's use of 0E63 is a number). 0E16 is the original's second copy of
// "GRAPPLED!!"; sf3_combat.c keeps 097A.
SPACE_STRING(str_air_mixed, 40, "OUR AIR HAS MIXED WITH THE ENEMIES AIR!"); /* 0A3B */
SPACE_STRING(str_air_supply_fmt, 57,
             "%s, WE HAVE ENOUGH FOR %d MONTHS, AND %d DAYS OF %s AIR.");        /* 0A63 */
SPACE_STRING(str_rammed_them, 26, "CAP'N! WE'VE RAMMED THEM!");                  /* 0DCE */
SPACE_STRING(str_enemy_takes_damage_fmt, 28, "ENEMY SHIP TAKES %d DAMAGE!");     /* 0DE8 */
SPACE_STRING(str_board_enemy_ship_q, 18, "BOARD ENEMY SHIP!");                   /* 0E04 */
SPACE_STRING(str_ram_grappled, 11, "GRAPPLED!!");                                /* 0E16 */
SPACE_STRING(str_sheared_them, 21, "SHEARED THEM! CAP'N!");                      /* 0E21 */
SPACE_STRING(str_they_rammed_us, 26, "CAP'N! THEY'VE RAMMED US!");               /* 0E36 */
SPACE_STRING(str_we_took_damage_fmt, 19, "WE TOOK %d DAMAGE!");                  /* 0E50 */
SPACE_STRING(str_they_sheared_us, 24, "THEY SHEARED US! CAP'N!");                /* 0E63 */
SPACE_STRING(str_crashed_fmt, 43, "CAP'N! WE'VE CRASHED! AND TAKEN %d DAMAGE!"); /* 0E7B */
SPACE_STRING(str_hit_by_debris, 39, "CAP'N! WE'VE BEEN HIT BY SPACE DEBRIS!");   /* 0EA6 */
SPACE_STRING(str_hull_5_damage, 26, "THE HULLS TAKEN 5 DAMAGE.");                /* 0ECD */
SPACE_STRING(str_crew_member_killed, 20, "CREW MEMBER KILLED!");                 /* 0EE7 */
SPACE_STRING(str_crit_default_crg, 12, "default.crg");                           /* 0EFB */
SPACE_STRING(str_cargo_damaged, 15, "CARGO DAMAGED.");                           /* 0F07 */
SPACE_STRING(str_helmsman_hurt, 21, "HELMSMAN BADLY HURT!");                     /* 0F16 */
SPACE_STRING(str_weapon_damaged, 16, "WEAPON DAMAGED!");                         /* 0F2B */
SPACE_STRING(str_rigging_damaged, 17, "RIGGING DAMAGED.");                       /* 0F3B */
SPACE_STRING(str_taken_10_damage, 23, "WE'VE TAKEN 10 DAMAGE!");                 /* 0F4C */
SPACE_STRING(str_enemy_ship_afire, 25, "THE ENEMY SHIP IS AFIRE!");              /* 0F63 */
SPACE_STRING(str_ship_afire, 19, "THE SHIP IS AFIRE!");                          /* 0F7C */
SPACE_STRING(str_speed_reduced, 21, "SHIPS SPEED REDUCED!");                     /* 0F8F */

// [DR-1.0.1 #232] The draws' divisor (r x k / 8000h) and the rolls' faces (CP_232 F-11).
enum { RAND_RANGE = 0x8000, D6 = 6, D10 = 10, D20 = 20, D30 = 30, D100 = 100 };

// [DR-1.0.1 #232] The touch (CP_232 F-1, F-2, F-12): the arcs (1 ahead, 2 behind), the test's
// range and size, the bounce's speed and half turn, the sounds (1 debris, 2 bounce, 3 crash) at
// 6000, 6001, the shake's rectangle and count.
enum {
    ARC_AHEAD = 1,
    ARC_BEHIND = 2,
    TOUCH_RANGE = 160,
    TOUCH_SIZE = 9999,
    BOUNCE_SPEED = 4,
    ANGLE_HALF = 0x200,
    ANGLE_MASK = 0x3FF,
    SOUND_DEBRIS = 1,
    SOUND_BOUNCE = 2,
    SOUND_CRASH = 3,
    SOUND_VOLUME = 6000,
    SOUND_PAN = 6001,
    SHAKE_TIMES = 4,
    SHAKE_X1 = 8,
    SHAKE_Y1 = 7,
    SHAKE_X2 = 0xA7,
    SHAKE_Y2 = 0x8E,
    COLLISION_ENEMY = 1
};

// [DR-1.0.1 #232] The orders and the outcomes (CP_232 F-3 to F-5): ram_order and enemy_intent 1
// ram, 2 shear, 3 grapple; the ram types 2 (boarding by chance), 3 (grapples, no damage), 4
// (grapples unless looted); the looted bit; tactic 6 out of the fight; hostility's floor 66 and its
// d30; the ram's tonnage divisor 10, the boarding chances' 5 and 20; the ram back's level + 50; two
// shears at most; the lines 14h (ours), 0Eh (theirs, the crits'), 04h (the crash, the worst),
// the box 20h; combat_state 2; the crew loop's d20 below 5 and 6d10.
enum {
    ORDER_RAM = 1,
    ORDER_SHEAR = 2,
    ORDER_GRAPPLE = 3,
    RAM_BOARDS = 2,
    RAM_GRAPPLES = 3,
    RAM_GRAPPLES_UNLOOTED = 4,
    FLAG_LOOTED = 0x01,
    TACTIC_OUT = 6,
    HOSTILITY_FLOOR = 66,
    RAM_DIVISOR = 10,
    BOARD_OURS_DIVISOR = 5,
    BOARD_THEIRS_DIVISOR = 20,
    RAM_BACK_BASE = 50,
    SHEARS_MAX = 2,
    COLOR_OURS = 0x14,
    COLOR_THEIRS = 0x0E,
    COLOR_WORST = 0x04,
    COLOR_CARGO = 0x07,
    COLOR_BOX = 0x20,
    STATE_GRAPPLED = 2,
    CRASH_HURT_BELOW = 5,
    CRASH_DICE_COUNT = 6,
    CRASH_DICE_SIDES = 10,
    CREW_HP_SLOTS = 120
};

_Static_assert(sizeof g_world.game.crew_hp / sizeof g_world.game.crew_hp[0] == CREW_HP_SLOTS,
               "01F2");

// [DR-1.0.1 #232] The air (CP_232 F-7): the lookout's position 5; our need's 106 a ton, the
// enemy's 64 a ton (<< 6); the share's percent; 30-day months; quality 0 good, 1 fouled; the
// captain's 26-byte name copied NUL-ended (CP_152 D-5).
enum {
    POSITION_HELM = 2,
    POSITION_LOOKOUT = 5,
    AIR_PER_TON = 106,
    ENEMY_AIR_SHIFT = 6,
    PERCENT = 100,
    SHARE_FLOOR = 2,
    DAYS_PER_MONTH = 30,
    QUALITY_GOOD = 0,
    QUALITY_FOULED = 1,
    CAPTAIN_NAME = sizeof g_party.crew[0].name
};

// [DR-1.0.1 #232] The critical effects (CP_232 F-8): ten effects; a dead member's -10; an officer's
// -50; the hulls' 5 and 10; the cargo's 80 of 100; the 10 officers and weapon slots; the enemy
// crew table's 144 (GD-1.0.1 PD-69).
enum {
    EFFECTS = 10,
    EFFECT_CREW = 0,
    EFFECT_HULL_5 = 1,
    EFFECT_CREW_2 = 2,
    EFFECT_CARGO = 3,
    EFFECT_WEAPON = 4,
    EFFECT_RIGGING = 5,
    EFFECT_HULL_10 = 6,
    EFFECT_FIRE = 7,
    EFFECT_SPEED = 8,
    EFFECT_HELMSMAN = 9,
    HP_DEAD = -10,
    OFFICER_HURT = 50,
    HULL_SMALL = 5,
    HULL_LARGE = 10,
    CARGO_LOST_BELOW = 80,
    CREW_FIRST_SAILOR = 2,
    PD78_CREW_FROM = 3,
    OFFICERS = 10,
    SLOTS = 10,
    ENEMY_LEADER = 1
};

_Static_assert(sizeof g_party.crew / sizeof g_party.crew[0] == OFFICERS, "+1E");
_Static_assert(sizeof g_world.game.ship.slots / sizeof g_world.game.ship.slots[0] == SLOTS, "+D6");
_Static_assert(sizeof g_world.enemy_crew_hp / sizeof g_world.enemy_crew_hp[0] ==
                   WORLD_ENEMY_CREW_HP_SLOTS,
               "02E2");

// [DR-1.0.1 #232] A byte read signed, 16-bit sums and differences, the low word of a product and
// SAR by 1, as the original's registers make them (no implementation-defined conversion).
static int8_t collide_s8(uint8_t v) { return v < 0x80u ? (int8_t)v : (int8_t)((int16_t)v - 0x100); }

static int16_t collide_add16(int16_t a, int16_t b)
{
    return collide_s16((uint16_t)((uint16_t)a + (uint16_t)b));
}

static int16_t collide_sub16(int16_t a, int16_t b)
{
    return collide_s16((uint16_t)((uint16_t)a - (uint16_t)b));
}

static int16_t collide_mul16(int16_t a, int16_t b)
{
    return collide_s16((uint16_t)((uint32_t)(uint16_t)a * (uint32_t)(uint16_t)b));
}

static int16_t collide_half(int16_t v)
{
    uint16_t u = (uint16_t)v;
    return collide_s16((uint16_t)((u >> 1) | (u & 0x8000u)));
}

// [DR-1.0.1 #232] A roll of 0 to k - 1 (or k + 1 to 0 for a negative k) from a draw: r x k /
// 8000h, C's truncating division as LDIV@'s. COLLIDE_ROLL writes each draw in its original's body,
// so that a trace build's rand.tsv names it (TA-1.0.1.1 §4.6; as sf3_combat.c's COMBAT_ROLL).
static int16_t collide_scale(int16_t r, int32_t k)
{
    return (int16_t)((int32_t)r * k / RAND_RANGE);
}

#define COLLIDE_ROLL(k) collide_scale(brand_rand(rng), (k))

// [DR-1.0.1 #232] A line in colour.
static void collide_line(const char *text, int16_t color) { textwin_print((char *)text, color); }

// [DR-1.0.1 #232] A sound at the touch's volume and pan when the sound is on.
static void collide_sound(uint8_t sound)
{
    if (g_prefs.sound != 0) {
        mel_sound_play(sound, SOUND_VOLUME, SOUND_PAN);
    }
}

// [DR-1.0.1 #232] CP_232 F-1: the ram speeds, o = ship_obj.speed and e = enemy_obj.speed (16-bit):
// head-on (fire_arc and enemy_fire_arc 1, 1) both o + e; (1, 2) both e - o and (2, 1) both o - e,
// a negative difference 1 and 0 kept; any other arcs each its own.
static void collide_ram_speeds(int16_t *ours, int16_t *theirs)
{
    const SF3_GAME *g = &g_world.game;
    int16_t o = g_world.dgroup.ship_obj.speed;
    int16_t e = g_world.dgroup.enemy_obj.speed;
    *ours = o;
    *theirs = e;
    if (g->fire_arc == ARC_AHEAD && g->enemy_fire_arc == ARC_AHEAD) {
        *ours = collide_add16(o, e);
        *theirs = *ours;
        return;
    }
    int16_t v = 0;
    if (g->fire_arc == ARC_AHEAD && g->enemy_fire_arc == ARC_BEHIND) {
        v = collide_sub16(e, o);
    } else if (g->fire_arc == ARC_BEHIND && g->enemy_fire_arc == ARC_AHEAD) {
        v = collide_sub16(o, e);
    } else {
        return;
    }
    *ours = v < 0 ? (int16_t)1 : v;
    *theirs = *ours;
}

// [DR-1.0.1 #232] A position unchanged, field by field.
static bool collide_same_pos(const SPACE_POS *a, const SPACE_POS *b)
{
    return a->x == b->x && a->y == b->y && a->cell_x == b->cell_x && a->cell_y == b->cell_y &&
           a->sys_x == b->sys_x && a->sys_y == b->sys_y;
}

// [DR-1.0.1 #232] CP_232 F-2, F-12: the rounds of a slide or a bounce. Each round moves mover
// (space_object_move) and tests (ship_collision_test(&g_world, 160, 9999)) until collision is not
// 1, then mover moves once more. TA-1.0.1.8 AD-17 (e): a round that left mover where it was with
// collision still 1 would repeat for good (nothing the move and the test read changes), which the
// shipped game never forms (a mode above 4, or a step of 0 on both axes): FATAL_PORT
// "ship_collision_resolve" right after that round's test, before its repeat.
static void collide_rounds(SPACE_OBJECT *mover)
{
    for (;;) {
        SPACE_POS before = mover->pos;
        space_object_move(mover);
        (void)ship_collision_test(&g_world, TOUCH_RANGE, TOUCH_SIZE);
        if (g_world.game.collision != COLLISION_ENEMY) {
            break;
        }
        if (collide_same_pos(&before, &mover->pos)) {
            proc_fatal(FATAL_PORT, 0, "ship_collision_resolve");
        }
    }
    space_object_move(mover);
}

// [DR-1.0.1 #232] CP_232 F-2: the bounce of mover, the ship in front: speed 4, its heading turned
// by 200h & 3FFh for the rounds, then put back.
static void collide_bounce(SPACE_OBJECT *mover)
{
    int16_t heading = mover->heading;
    mover->speed = BOUNCE_SPEED;
    mover->heading = collide_s16((uint16_t)(((uint16_t)heading + ANGLE_HALF) & ANGLE_MASK));
    collide_rounds(mover);
    mover->heading = heading;
}

// [DR-1.0.1 #232] CP_232 F-1-F-5, F-9, F-11, F-12; D-10's GD:PD-79: our ship touching the enemy's
// on g_world, g_party, g_prefs and g_rand (TA-1.0.1.8 §12 seam 3). The ram speeds (F-1). A shear
// (ram_order 2 or enemy_intent 2) slides our ship clear when its speed is not 0, else the enemy's
// when its speed is not 0; GD-1.0.1 PD-79 (TA-1.0.1.8 AD-22): both 0 moves neither ship and runs
// no ship_collision_test. Anything else: sound 2 (the sound on), the bounce of our ship (fire_arc
// 1) or the enemy's, then both speeds 0 and enemy_helm 0. Then view_shake(4, 8, 7, A7h, 8Eh) and
// air_mix_grappled. Our order (ram_order not 0): the fight's start unless tactic 6 (tactic 0, a
// hostility below 66 signed 66 + d30, fight_started; no song); a ram "CAP'N! WE'VE RAMMED THEM!",
// unless our ram_type is 3 the enemy's hull less (tonnage / 10) x our speed (16-bit), its line,
// ship_critical_damage(d10, 1), and with ram_type 2 a d100 below the enemy's tonnage / 5 (not 0,
// not looted) and OK to "BOARD ENEMY SHIP!" grapple ("GRAPPLED!!", combat_state 2); ram_type 3, or
// 4 not looted, grapples. A shear: enemy.speed's byte - 1 when not 0, enemy_obj.speed cut to it
// (signed), "SHEARED THEM! CAP'N!", rigging_hits_dealt + 1 (8-bit). An enemy with a ram_type, no
// intent and not out of the fight rams back on a d100 below enemy_level + 50. Its grapple (intent
// 3, not looted): "GRAPPLED!!", combat_state 2, enemy_fired 0. Its ram: "CAP'N! THEY'VE RAMMED
// US!" (0Eh), enemy_fired 0; unless its ram_type is 3 our hull less its (tonnage / 10) x its speed,
// "WE TOOK %d DAMAGE!" (0Eh), ship_critical_damage(d10, 0), then boarding on a d100 below the
// damage, or our tonnage / 20 for ram_type 2 (GD §13; not 0, not looted); ram_type 3, or 4 not
// looted, grapples (a type 4 that boarded prints it twice). Its shear (intent 2, fewer than 2
// rigging_hits_taken): our ship.speed's byte - 1 when not 0, ship_obj.speed cut to it, "THEY
// SHEARED US! CAP'N!" (0Eh), rigging_hits_taken + 1. Neither order nor intent: the crash (F-5):
// sound 3, both speeds and enemy_helm 0, unless tactic 6 tactic 0 and hostility + d30 (no floor, no
// fight_started); the bigger ship (signed tonnage) loses the smaller one's hull (at least 1) and
// takes the crit, the smaller one's hull halved (SAR 1), our crew's loop when it falls below 1
// (whichever ship: GD §13); ours smaller: the enemy's hull less ours (no floor); equal: both
// halved, a crit on each (ours first). The loop: for i below encounter_crew (signed) a d20 below 5
// costs crew_hp[i] 6d10; the line's number is then the loop's count, else the enemy's floored hull
// (ours bigger) or our hull SAR 1. "CAP'N! WE'VE CRASHED! AND TAKEN %d DAMAGE!" in 04h. Every path
// ends with enemy_intent and ram_order 0. Our lines are in 14h. FATAL_PORT "ship_collision_resolve"
// (TA-1.0.1.8 AD-17 (c), (e)): the loop reaching index 120, before that member's draw
// (encounter_crew is at most 120: GD-1.0.1 PD-68), and collide_rounds' unmoved round. Draws (F-11):
// the start's d30; the ram's d10 and its crit's, the boarding's d100; the ram back's d100; the
// enemy's ram's d10, its crit's and the boarding's d100; the crash's d30, its crits and the loop's
// d20 per member (+ 6 on a hit).
// Original: SF3 ship_collision_resolve (CODE_0FC6:0009)
void ship_collision_resolve(void)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &g_world.dgroup;
    SF3_GAME *g = &g_world.game;
    BorlandRand *rng = &g_rand;
    int16_t ours = 0;
    int16_t theirs = 0;
    collide_ram_speeds(&ours, &theirs);
    if (g->ram_order == ORDER_SHEAR || g->enemy_intent == ORDER_SHEAR) {
        if (d->ship_obj.speed != 0) {
            collide_rounds(&d->ship_obj);
        } else if (d->enemy_obj.speed != 0) {
            collide_rounds(&d->enemy_obj);
        }
        // [DR-1.0.1 #232] GD-1.0.1 PD-79 (TA-1.0.1.8 §4.4, AD-22; CP_232 D-10): both ships
        // stopped, where the original's enemy slide never ended, move neither and test nothing;
        // the end below clears both orders, as on every path.
    } else {
        collide_sound(SOUND_BOUNCE);
        collide_bounce(g->fire_arc == ARC_AHEAD ? &d->ship_obj : &d->enemy_obj);
        d->ship_obj.speed = 0;
        d->enemy_obj.speed = 0;
        g->enemy_helm = 0;
    }
    view_shake(SHAKE_TIMES, SHAKE_X1, SHAKE_Y1, SHAKE_X2, SHAKE_Y2);
    air_mix_grappled();
    if (g->ram_order != 0) {
        if (g->enemy_tactic != TACTIC_OUT) {
            g->enemy_tactic = 0;
            if (g->hostility < HOSTILITY_FLOOR) {
                g->hostility = (int16_t)(HOSTILITY_FLOOR + COLLIDE_ROLL(D30));
            }
            g->fight_started = 1;
        }
        if (g->ram_order == ORDER_RAM) {
            collide_line(str_rammed_them, COLOR_OURS);
            if (g->ship.ram_type != RAM_GRAPPLES) {
                int16_t dmg = collide_mul16((int16_t)(g->ship.tonnage / RAM_DIVISOR), ours);
                g->enemy.hull = collide_sub16(g->enemy.hull, dmg);
                snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_enemy_takes_damage_fmt, (int)dmg);
                collide_line(g_sprintf_buf, COLOR_OURS);
                ship_critical_damage(COLLIDE_ROLL(D10), 1);
                int16_t q = (int16_t)(g->enemy.tonnage / BOARD_OURS_DIVISOR);
                if (g->ship.ram_type == RAM_BOARDS && q != 0 && (g->flags & FLAG_LOOTED) == 0 &&
                    COLLIDE_ROLL(D100) < q &&
                    gui_confirm_box(str_board_enemy_ship_q, COLOR_BOX) != 0) {
                    collide_line(str_ram_grappled, COLOR_OURS);
                    d->combat_state = STATE_GRAPPLED;
                }
            }
            if (g->ship.ram_type == RAM_GRAPPLES ||
                (g->ship.ram_type == RAM_GRAPPLES_UNLOOTED && (g->flags & FLAG_LOOTED) == 0)) {
                collide_line(str_ram_grappled, COLOR_OURS);
                d->combat_state = STATE_GRAPPLED;
            }
        }
        if (g->ram_order == ORDER_SHEAR) {
            if (g->enemy.speed != 0) {
                g->enemy.speed = (uint8_t)(g->enemy.speed - 1u);
            }
            if (collide_s8(g->enemy.speed) < d->enemy_obj.speed) {
                d->enemy_obj.speed = collide_s8(g->enemy.speed);
            }
            collide_line(str_sheared_them, COLOR_OURS);
            g->rigging_hits_dealt = (uint8_t)(g->rigging_hits_dealt + 1u);
        }
    }
    if (g->enemy.ram_type != 0 && g->enemy_intent == 0 && g->enemy_tactic != TACTIC_OUT &&
        COLLIDE_ROLL(D100) < (int16_t)(g_world.enemy_crew.enemy_level + RAM_BACK_BASE)) {
        g->enemy_intent = ORDER_RAM;
    }
    if (g->enemy_intent != 0) {
        if (g->enemy_intent == ORDER_GRAPPLE && (g->flags & FLAG_LOOTED) == 0) {
            collide_line(str_ram_grappled, COLOR_OURS);
            d->combat_state = STATE_GRAPPLED;
            g->enemy_fired = 0;
        }
        if (g->enemy_intent == ORDER_RAM) {
            collide_line(str_they_rammed_us, COLOR_THEIRS);
            g->enemy_fired = 0;
            if (g->enemy.ram_type != RAM_GRAPPLES) {
                int16_t dmg = collide_mul16((int16_t)(g->enemy.tonnage / RAM_DIVISOR), theirs);
                g->ship.hull = collide_sub16(g->ship.hull, dmg);
                snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_we_took_damage_fmt, (int)dmg);
                collide_line(g_sprintf_buf, COLOR_THEIRS);
                ship_critical_damage(COLLIDE_ROLL(D10), 0);
                int16_t q = dmg;
                if (g->enemy.ram_type == RAM_BOARDS) {
                    q = (int16_t)(g->ship.tonnage / BOARD_THEIRS_DIVISOR);
                }
                if (q != 0 && (g->flags & FLAG_LOOTED) == 0 && COLLIDE_ROLL(D100) < q) {
                    collide_line(str_ram_grappled, COLOR_OURS);
                    d->combat_state = STATE_GRAPPLED;
                }
            }
            if (g->enemy.ram_type == RAM_GRAPPLES ||
                (g->enemy.ram_type == RAM_GRAPPLES_UNLOOTED && (g->flags & FLAG_LOOTED) == 0)) {
                collide_line(str_ram_grappled, COLOR_OURS);
                d->combat_state = STATE_GRAPPLED;
            }
        }
        if (g->enemy_intent == ORDER_SHEAR && g->rigging_hits_taken < SHEARS_MAX) {
            if (g->ship.speed != 0) {
                g->ship.speed = (uint8_t)(g->ship.speed - 1u);
            }
            if (collide_s8(g->ship.speed) < d->ship_obj.speed) {
                d->ship_obj.speed = collide_s8(g->ship.speed);
            }
            collide_line(str_they_sheared_us, COLOR_THEIRS);
            g->rigging_hits_taken = (uint8_t)(g->rigging_hits_taken + 1u);
        }
    }
    if (g->ram_order == 0 && g->enemy_intent == 0) {
        collide_sound(SOUND_CRASH);
        d->ship_obj.speed = 0;
        d->enemy_obj.speed = 0;
        g->enemy_helm = 0;
        if (g->enemy_tactic != TACTIC_OUT) {
            g->enemy_tactic = 0;
            g->hostility = collide_add16(g->hostility, COLLIDE_ROLL(D30));
        }
        int16_t n = 0;
        bool hurt = false;
        if (g->ship.tonnage > g->enemy.tonnage) {
            n = g->enemy.hull < 1 ? (int16_t)1 : g->enemy.hull;
            g->ship.hull = collide_sub16(g->ship.hull, n);
            ship_critical_damage(COLLIDE_ROLL(D10), 0);
            g->enemy.hull = collide_half(g->enemy.hull);
            hurt = g->enemy.hull < 1;
        } else {
            n = collide_half(g->ship.hull);
            if (g->ship.tonnage < g->enemy.tonnage) {
                g->enemy.hull = collide_sub16(g->enemy.hull, g->ship.hull);
                ship_critical_damage(COLLIDE_ROLL(D10), 1);
                g->ship.hull = collide_half(g->ship.hull);
                hurt = g->ship.hull < 1;
            } else {
                g->enemy.hull = collide_half(g->enemy.hull);
                ship_critical_damage(COLLIDE_ROLL(D10), 0);
                g->ship.hull = collide_half(g->ship.hull);
                ship_critical_damage(COLLIDE_ROLL(D10), 1);
            }
        }
        if (hurt) {
            static const DICE crash_dice = {CRASH_DICE_SIDES, CRASH_DICE_COUNT, 0};
            int16_t i = 0;
            for (; i < g_party.encounter_crew; i++) {
                if (i >= CREW_HP_SLOTS) {
                    proc_fatal(FATAL_PORT, 0, "ship_collision_resolve");
                }
                if (COLLIDE_ROLL(D20) < CRASH_HURT_BELOW) {
                    g->crew_hp[i] = collide_sub16(g->crew_hp[i], dice_roll(rng, &crash_dice));
                }
            }
            n = i;
        }
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_crashed_fmt, (int)n);
        collide_line(g_sprintf_buf, COLOR_WORST);
    }
    g->enemy_intent = 0;
    g->ram_order = 0;
}

// [DR-1.0.1 #232] CP_232 F-7; D-10's GD:PD-77: the two ships' air mixed on g_world and g_party
// (it prints). With a lookout (crew_positions[5]) "OUR AIR HAS MIXED WITH THE ENEMIES AIR!" first.
// Our need: ship.crew, or 1 when (16-bit) (ship.tonnage x 106) / ship.crew is 0; GD-1.0.1 PD-77
// (TA-1.0.1.8 AD-22): ship.crew 0 makes it 1 without the division. The enemy's: (16-bit)
// (enemy.tonnage << 6) / ((crew_min + crew_max) SAR 1). The pool: both airs, our air again and the
// enemy's again each when OUR quality is 0 (GD §13: ours tested twice), 16-bit. Our share: the
// pool x ((16-bit) (ship.tonnage x 100) / both tonnages), cut to 16 bits, / 100; the enemy's the
// pool less it; each below 2 is 2. A share above its need (signed) is share / 2 days of good air,
// else share days of fouled air. With a lookout "<captain>, WE HAVE ENOUGH FOR <air / 30> MONTHS,
// AND <the rest> DAYS OF <quality> AIR." Both lines in 14h; no draw. TA-1.0.1.8 AD-17 (b): a
// half-sum or a tonnage sum of 0, which the shipped game never forms (SHIPS.SHI's least half-sum
// 6, the citadel's 75; tonnages at least 10), is FATAL_PORT "air_mix_grappled" before its
// division.
// Original: SF3 air_mix_grappled (CODE_0BC5:2A17)
void air_mix_grappled(void)
{
    SJ_TRACE_FN();
    SF3_GAME *g = &g_world.game;
    bool lookout = g_party.crew_positions[POSITION_LOOKOUT] != 0;
    if (lookout) {
        collide_line(str_air_mixed, COLOR_OURS);
    }
    int16_t air_o = g->ship.air;
    int16_t air_e = g->enemy.air;
    bool good = g->ship.air_quality == QUALITY_GOOD;
    int16_t need_o = 1;
    if (g->ship.crew != 0) {
        int16_t q = (int16_t)(collide_mul16(g->ship.tonnage, AIR_PER_TON) / (int16_t)g->ship.crew);
        need_o = q == 0 ? (int16_t)1 : (int16_t)g->ship.crew;
    }
    // [DR-1.0.1 #232] GD-1.0.1 PD-77 (TA-1.0.1.8 §4.4, AD-22; CP_232 D-10): ship.crew 0, where the
    // original divided by 0, keeps the need of 1 above without the division.
    int16_t half = collide_half((int16_t)(g->enemy.crew_min + g->enemy.crew_max));
    if (half == 0) {
        proc_fatal(FATAL_PORT, 0, "air_mix_grappled");
    }
    int16_t need_e =
        (int16_t)(collide_s16((uint16_t)((uint16_t)g->enemy.tonnage << ENEMY_AIR_SHIFT)) / half);
    int16_t pool = collide_add16(air_o, air_e);
    if (good) {
        pool = collide_add16(pool, air_o);
        pool = collide_add16(pool, air_e);
    }
    int16_t tons = collide_add16(g->ship.tonnage, g->enemy.tonnage);
    if (tons == 0) {
        proc_fatal(FATAL_PORT, 0, "air_mix_grappled");
    }
    int16_t pct =
        collide_s16((uint16_t)(int32_t)(collide_mul16(g->ship.tonnage, PERCENT) / (int32_t)tons));
    int16_t share_o = (int16_t)(collide_mul16(pool, pct) / PERCENT);
    int16_t share_e = collide_sub16(pool, share_o);
    if (share_o < SHARE_FLOOR) {
        share_o = SHARE_FLOOR;
    }
    if (share_e < SHARE_FLOOR) {
        share_e = SHARE_FLOOR;
    }
    if (share_o > need_o) {
        g->ship.air = (int16_t)(share_o / 2);
        g->ship.air_quality = QUALITY_GOOD;
    } else {
        g->ship.air = share_o;
        g->ship.air_quality = QUALITY_FOULED;
    }
    if (share_e > need_e) {
        g->enemy.air = (int16_t)(share_e / 2);
        g->enemy.air_quality = QUALITY_GOOD;
    } else {
        g->enemy.air = share_e;
        g->enemy.air_quality = QUALITY_FOULED;
    }
    if (lookout) {
        int16_t months = (int16_t)(g->ship.air / DAYS_PER_MONTH);
        int16_t days = collide_sub16(g->ship.air, collide_mul16(months, DAYS_PER_MONTH));
        char captain[CAPTAIN_NAME + 1];
        memcpy(captain, g_party.crew[0].name, CAPTAIN_NAME);
        captain[CAPTAIN_NAME] = '\0';
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_air_supply_fmt, captain, (int)months,
                 (int)days, g_air_quality_names[g->ship.air_quality]);
        collide_line(g_sprintf_buf, COLOR_OURS);
    }
}

// [DR-1.0.1 #232] CP_232 F-6, F-9: a debris hit on g_world, g_prefs and g_rand (it prints): sound 1
// (the sound on), "CAP'N! WE'VE BEEN HIT BY SPACE DEBRIS!" in 0Eh, our hull less 1 + (r x 2) /
// 8000h (16-bit), asteroid_hits + 1 (8-bit), view_shake(4, 8, 7, A7h, 8Eh), then
// debris[collision_debris].view 0, its speed kept (the collision tests skip a view of 0). One draw.
// TA-1.0.1.8 AD-17 (c): collision_debris past the 12, which the shipped game never forms (it is
// below debris_max, at most 12: C6 AD-8), is FATAL_PORT "debris_hit_ship" before the write.
// Original: SF3 debris_hit_ship (CODE_0FC6:091C)
void debris_hit_ship(void)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &g_world.dgroup;
    SF3_GAME *g = &g_world.game;
    BorlandRand *rng = &g_rand;
    collide_sound(SOUND_DEBRIS);
    collide_line(str_hit_by_debris, COLOR_THEIRS);
    int16_t loss = (int16_t)(COLLIDE_ROLL(2) + 1);
    g->ship.hull = collide_sub16(g->ship.hull, loss);
    d->asteroid_hits = (uint8_t)(d->asteroid_hits + 1u);
    view_shake(SHAKE_TIMES, SHAKE_X1, SHAKE_Y1, SHAKE_X2, SHAKE_Y2);
    if (g->collision_debris >= DEBRIS) {
        proc_fatal(FATAL_PORT, 0, "debris_hit_ship");
    }
    d->debris[g->collision_debris].view = 0;
}

// [DR-1.0.1 #232] CP_232 F-9: a crew index i the original wrote outside its table of n words,
// which the shipped game never forms: FATAL_PORT "ship_critical_damage" before the access.
static uint16_t collide_crew_index(int16_t i, uint16_t n)
{
    if ((uint16_t)i >= n) {
        proc_fatal(FATAL_PORT, 0, "ship_critical_damage");
    }
    return (uint16_t)i;
}

// [DR-1.0.1 #232] CP_232 F-8, F-9 (effects 3 and 9): the helmsman's walk, the first officer i
// below officers_alive (signed) whose id (16-bit) is crew_positions[2] (zero-extended): hp - 50,
// spell_lock 1; true when found. An officer index of 10 reached below officers_alive (more than 10
// alive, which the shipped game never has) is FATAL_PORT "ship_critical_damage" before its read.
static bool collide_helmsman(void)
{
    int16_t i = 0;
    while (i < g_party.officers_alive) {
        if (i >= OFFICERS) {
            proc_fatal(FATAL_PORT, 0, "ship_critical_damage");
        }
        if ((uint16_t)g_party.crew[i].id == g_party.crew_positions[POSITION_HELM]) {
            break;
        }
        i++;
    }
    if (i >= g_party.officers_alive) {
        return false;
    }
    CHARACTER *ch = &g_party.crew[i];
    ch->hp = collide_sub16(ch->hp, OFFICER_HURT);
    ch->spell_lock = 1;
    return true;
}

// [DR-1.0.1 #232] CP_232 F-8 (effect 3); GD-1.0.1 PD-76 (TA-1.0.1.8 §4.6, AD-21): record k of
// cargo's n lost, the records k + 1 to n - 1 moved down one at full width when k is below n - 1.
static void collide_cargo_drop(CARGO *cargo, int16_t n, int16_t k)
{
    if (k < collide_sub16(n, 1)) {
        size_t moved = (size_t)((int32_t)n - (int32_t)k - 1) * sizeof(CARGO);
        memmove(&cargo[k], &cargo[k + 1], moved);
    }
}

// [DR-1.0.1 #232] CP_232 F-8-F-11; D-10's GD:PD-78: critical effect roll on our ship (enemy 0) or
// the enemy's, on g_world, g_party and g_rand (it prints our lines). roll above 9 (unsigned)
// nothing. 0: i = r x encounter_crew / 8000h, an officer below officers_alive (signed) hp - 50,
// crew_hp[i] -10 / i = r x enemy_crew_count / 8000h, enemy_crew_hp[i] -10, i 1 tactic 6. 1: hull -
// 5, "THE HULLS TAKEN 5 DAMAGE." / hull - 5. 2: i drawn as r x OUR encounter_crew / 8000h until at
// least 2 (both sides: GD §13), crew_hp[i] -10 and "CREW MEMBER KILLED!" / enemy_crew_hp[i] -10;
// GD-1.0.1 PD-78 (TA-1.0.1.8 AD-22): encounter_crew below 3 (signed) returns after the first draw,
// writing nothing. 3: a d100 below 80 loses a DEFAULT.CRG record (k = r x n / 8000h, the later ones
// moved down at full width: GD-1.0.1 PD-76, AD-21), saved, "CARGO DAMAGED." (07h); none (or no
// file: the count 0, F-10) nothing; else the helmsman's walk, found hp - 50 and spell_lock 1,
// crew_positions[2] 0 and "HELMSMAN BADLY HURT!" found or not / a d100 not below 80
// enemy_crew_hp[1] -10, tactic 6. 4: the first slot of 10 with an item, that weapon's charges 0,
// "WEAPON DAMAGED!" (04h); none nothing / enemy_weapons, no line. 5: maneuver above
// maneuver_penalty (both signed) maneuver - 1, penalty + 1 (8-bit), "RIGGING DAMAGED." / the
// enemy's bytes, no line; else a d10 is the next effect. 6: hull - 10, "WE'VE TAKEN 10 DAMAGE!"
// (04h) / hull - 10. 7: fire 1 + d6, fire_minute and fire_second the clock's low bytes, "THE SHIP
// IS AFIRE!" / the enemy's, "THE ENEMY SHIP IS AFIRE!" (both 04h). 8: speed (signed) not
// speed_penalty (zero-extended) speed - 1, penalty + 1 (8-bit), "SHIPS SPEED REDUCED!" / the
// enemy's bytes, no line; else a d10 is the next effect. 9: the helmsman's walk, found hp - 50,
// spell_lock 1 and "HELMSMAN BADLY HURT!", crew_positions[2] 0 / tactic 6, enemy_crew_hp[1] -10.
// Other lines 0Eh. FATAL_PORT "ship_critical_damage" (TA-1.0.1.8 AD-17 (c); F-9) for an index
// outside crew_hp's 120 words or the enemy table's 144 and an officer index of 10 or more, before
// the access. Original: SF3 ship_critical_damage (CODE_0FC6:0A0D)
void ship_critical_damage(int16_t roll, int16_t enemy)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &g_world.dgroup;
    SF3_GAME *g = &g_world.game;
    BorlandRand *rng = &g_rand;
    for (;;) {
        if ((uint16_t)roll >= EFFECTS) {
            return;
        }
        switch (roll) {
        case EFFECT_CREW:
            if (enemy != 0) {
                int16_t i = COLLIDE_ROLL(g_world.enemy_crew.enemy_crew_count);
                g_world.enemy_crew_hp[collide_crew_index(i, WORLD_ENEMY_CREW_HP_SLOTS)] = HP_DEAD;
                if (i == ENEMY_LEADER) {
                    g->enemy_tactic = TACTIC_OUT;
                }
                return;
            } else {
                int16_t i = COLLIDE_ROLL(g_party.encounter_crew);
                if (i < g_party.officers_alive) {
                    CHARACTER *ch = &g_party.crew[collide_crew_index(i, OFFICERS)];
                    ch->hp = collide_sub16(ch->hp, OFFICER_HURT);
                }
                g->crew_hp[collide_crew_index(i, CREW_HP_SLOTS)] = HP_DEAD;
                return;
            }
        case EFFECT_HULL_5:
            if (enemy != 0) {
                g->enemy.hull = collide_sub16(g->enemy.hull, HULL_SMALL);
                return;
            }
            g->ship.hull = collide_sub16(g->ship.hull, HULL_SMALL);
            collide_line(str_hull_5_damage, COLOR_THEIRS);
            return;
        case EFFECT_CREW_2: {
            int16_t i = COLLIDE_ROLL(g_party.encounter_crew);
            // [DR-1.0.1 #232] GD-1.0.1 PD-78 (TA-1.0.1.8 §4.4, AD-22; CP_232 D-10): with fewer
            // than 3 crew no draw can reach index 2, where the original drew for good: after the
            // original's first draw, nothing is written and no line printed.
            if (g_party.encounter_crew < PD78_CREW_FROM) {
                return;
            }
            while (i < CREW_FIRST_SAILOR) {
                i = COLLIDE_ROLL(g_party.encounter_crew);
            }
            if (enemy != 0) {
                g_world.enemy_crew_hp[collide_crew_index(i, WORLD_ENEMY_CREW_HP_SLOTS)] = HP_DEAD;
                return;
            }
            g->crew_hp[collide_crew_index(i, CREW_HP_SLOTS)] = HP_DEAD;
            collide_line(str_crew_member_killed, COLOR_THEIRS);
            return;
        }
        case EFFECT_CARGO:
            if (enemy != 0) {
                if (COLLIDE_ROLL(D100) < CARGO_LOST_BELOW) {
                    return;
                }
                g_world.enemy_crew_hp[ENEMY_LEADER] = HP_DEAD;
                g->enemy_tactic = TACTIC_OUT;
                return;
            }
            if (COLLIDE_ROLL(D100) < CARGO_LOST_BELOW) {
                int16_t n = 0;
                CARGO *cargo = cargo_file_load(str_crit_default_crg, &n);
                if (n == 0) {
                    return;
                }
                int16_t k = COLLIDE_ROLL(n);
                collide_cargo_drop(cargo, n, k);
                n = collide_sub16(n, 1);
                cargo_file_save(cargo, str_crit_default_crg, n);
                mem_free(cargo, NULL);
                collide_line(str_cargo_damaged, COLOR_CARGO);
                return;
            }
            (void)collide_helmsman();
            g_party.crew_positions[POSITION_HELM] = 0;
            collide_line(str_helmsman_hurt, COLOR_THEIRS);
            return;
        case EFFECT_WEAPON: {
            const SHIP *ship = enemy != 0 ? &g->enemy : &g->ship;
            int i = 0;
            while (i < SLOTS && ship->slots[i].item == 0) {
                i++;
            }
            if (i >= SLOTS) {
                return;
            }
            if (enemy != 0) {
                g->enemy_weapons[i].charges = 0;
                return;
            }
            g->weapons[i].charges = 0;
            collide_line(str_weapon_damaged, COLOR_WORST);
            return;
        }
        case EFFECT_RIGGING:
            if (enemy != 0) {
                if (collide_s8(g->enemy.maneuver) > collide_s8(g->enemy_maneuver_penalty)) {
                    g->enemy.maneuver = (uint8_t)(g->enemy.maneuver - 1u);
                    g->enemy_maneuver_penalty = (uint8_t)(g->enemy_maneuver_penalty + 1u);
                    return;
                }
            } else if (collide_s8(g->ship.maneuver) > g->maneuver_penalty) {
                g->ship.maneuver = (uint8_t)(g->ship.maneuver - 1u);
                g->maneuver_penalty = collide_s8((uint8_t)((uint8_t)g->maneuver_penalty + 1u));
                collide_line(str_rigging_damaged, COLOR_THEIRS);
                return;
            }
            roll = COLLIDE_ROLL(D10);
            break;
        case EFFECT_HULL_10:
            if (enemy != 0) {
                g->enemy.hull = collide_sub16(g->enemy.hull, HULL_LARGE);
                return;
            }
            g->ship.hull = collide_sub16(g->ship.hull, HULL_LARGE);
            collide_line(str_taken_10_damage, COLOR_WORST);
            return;
        case EFFECT_FIRE: {
            int8_t fire = collide_s8((uint8_t)(COLLIDE_ROLL(D6) + 1));
            if (enemy != 0) {
                g->enemy_fire = fire;
                d->enemy_fire_minute = (uint8_t)(uint16_t)d->minute;
                d->enemy_fire_second = (uint8_t)(uint32_t)d->second;
                collide_line(str_enemy_ship_afire, COLOR_WORST);
                return;
            }
            g->fire = fire;
            d->fire_minute = (uint8_t)(uint16_t)d->minute;
            d->fire_second = (uint8_t)(uint32_t)d->second;
            collide_line(str_ship_afire, COLOR_WORST);
            return;
        }
        case EFFECT_SPEED:
            if (enemy != 0) {
                if ((int16_t)collide_s8(g->enemy.speed) != (int16_t)g->enemy_speed_penalty) {
                    g->enemy.speed = (uint8_t)(g->enemy.speed - 1u);
                    g->enemy_speed_penalty = (uint8_t)(g->enemy_speed_penalty + 1u);
                    return;
                }
            } else if ((int16_t)collide_s8(g->ship.speed) != (int16_t)g->speed_penalty) {
                g->ship.speed = (uint8_t)(g->ship.speed - 1u);
                g->speed_penalty = (uint8_t)(g->speed_penalty + 1u);
                collide_line(str_speed_reduced, COLOR_THEIRS);
                return;
            }
            roll = COLLIDE_ROLL(D10);
            break;
        default: // EFFECT_HELMSMAN
            if (enemy != 0) {
                g->enemy_tactic = TACTIC_OUT;
                g_world.enemy_crew_hp[ENEMY_LEADER] = HP_DEAD;
                return;
            }
            if (collide_helmsman()) {
                collide_line(str_helmsman_hurt, COLOR_THEIRS);
            }
            g_party.crew_positions[POSITION_HELM] = 0;
            return;
        }
    }
}

// ================================================================== [DR-1.0.1 #233] T-3.6

// [DR-1.0.1 #233] The wreck's strings (GLOBALS.tsv; SF3.bin), this file their only reader (CP_233
// D-8).
SPACE_STRING(str_log_destroyed_enemy, 23, " Destroyed enemy ship!");    /* 0FA4 */
SPACE_STRING(str_break0, 7, "break0");                                  /* 0FBB */
SPACE_STRING(str_enemy_destroyed_fmt, 26, "ENEMY SHIP DESTROYED, %s."); /* 0FC2 */

// [DR-1.0.1 #233] The wreck (CP_233 F-4): four frames to an image, image 9 the end; the nine
// images, the digit of "break0" and the original's code for a missing one; the line's 14h; the
// wreck's song 6; the shots' ten; story stage 7, its encounters' 6 and its step 2; the MSH header's
// width and height (MSH.md "Layout").
enum {
    WRECK_FRAMES = 4,
    WRECK_END = 9,
    WRECK_IMAGES = 9,
    BREAK_DIGIT = 5,
    ERROR_BREAK = 0x5C1,
    COLOR_WRECK = 0x14,
    SONG_WRECK = 6,
    SHOTS = 10,
    STAGE_7 = 7,
    STAGE_7_ENCOUNTERS = 6,
    STAGE_STEP = 2,
    MSH_WIDTH = 4,
    MSH_HEIGHT = 6
};

_Static_assert(sizeof g_sf3.enemy_ship_images / sizeof g_sf3.enemy_ship_images[0] == WRECK_IMAGES,
               "6A8E");

// [DR-1.0.1 #233] The enemy's nine images freed, each pointer cleared (C7's helper's way).
static void collide_free_enemy_images(void)
{
    for (int i = 0; i < WRECK_IMAGES; i++) {
        if (g_sf3.enemy_ship_images[i] != NULL) {
            mem_free_wrapper(g_sf3.enemy_ship_images[i], NULL);
            g_sf3.enemy_ship_images[i] = NULL;
        }
    }
}

// [DR-1.0.1 #233] An image's little-endian 16-bit header word at off (sf3_frame.c's helper).
static uint16_t collide_u16(const uint8_t *p, int off)
{
    return (uint16_t)(p[off] | ((uint16_t)p[off + 1] << 8));
}

// [DR-1.0.1 #233] The fight's end at wreck frame 36 (CP_233 F-4, D-8): GD-1.0.1 PD-53 (TA-1.0.1.8
// AD-7) space_sailors_hp_store first, where the original ends the fight; combat_state and the
// wreck's count 0; the images freed; the travel panel back (button_panel_redraw, the travel buttons
// after the panel, the dispatcher reset, the buttons drawn; GD-1.0.1 RL-4: no panel, where the
// original wrote through it, is FATAL_PORT before the redraw, CP_160 D-6's place); " Destroyed
// enemy ship!", the enemy's hull 0, caplog_encounter_summary; at story stage 7 the trigger, and
// with 6 encounters (signed) the stage + 2, the argument and the count 0, the trigger 1. No draw.
static void collide_wreck_end(WorldDgroup *d, SF3_GAME *g)
{
    // GD-1.0.1 PD-53, TA-1.0.1.8 AD-7 (CP_233 D-8).
    space_sailors_hp_store(&g_world);
    d->combat_state = 0;
    d->enemy_destroyed = 0;
    collide_free_enemy_images();
    if (g_panel_last_button == NULL) {
        proc_fatal(FATAL_PORT, 0, "enemy_destroyed_update");
    }
    button_panel_redraw();
    g_panel_last_button->next = g_sf3.nspace_buttons;
    (void)gui_dispatch(g_screen_buttons, NULL, NULL, -1);
    gui_redraw_buttons(g_sf3.nspace_buttons);
    caplog_append((char *)str_log_destroyed_enemy);
    g->enemy.hull = 0;
    caplog_encounter_summary(&g_world, &g_party);
    if (d->story_stage != STAGE_7) {
        return;
    }
    d->story_trigger = 1;
    if (d->story_count >= STAGE_7_ENCOUNTERS) {
        d->story_stage = collide_s16((uint16_t)((uint16_t)d->story_stage + STAGE_STEP));
        d->story_arg = 0;
        d->story_trigger = 1;
        d->story_count = 0;
    }
}

// [DR-1.0.1 #233] The wreck's first frame (CP_233 F-4): the images freed and BREAK0-8 loaded in
// their place (NULL: the original's error_exit(5C1h), unreachable: C2's FATAL_FILE for the
// required files comes first); "ENEMY SHIP DESTROYED, <captain>." in 14h; the ten shots of each
// side stopped (the small arms kept, GD-1.0.1 RL-1); the enemy gone; sound 2 under the sound
// setting; the music stopped and song 6 played.
static void collide_wreck_start(WorldDgroup *d)
{
    collide_free_enemy_images();
    char name[sizeof str_break0];
    memcpy(name, str_break0, sizeof name);
    for (int i = 0; i < WRECK_IMAGES; i++) {
        name[BREAK_DIGIT] = (char)('0' + i);
        g_sf3.enemy_ship_images[i] = msh_load(name);
        if (g_sf3.enemy_ship_images[i] == NULL) {
            error_exit(ERROR_BREAK);
        }
    }
    char captain[CAPTAIN_NAME + 1];
    memcpy(captain, g_party.crew[0].name, CAPTAIN_NAME);
    captain[CAPTAIN_NAME] = '\0';
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_enemy_destroyed_fmt, captain);
    textwin_print(g_sprintf_buf, COLOR_WRECK);
    for (int i = 0; i < SHOTS; i++) {
        d->shots[i].speed = 0;
        d->enemy_shots[i].speed = 0;
    }
    d->enemy_present = 0;
    collide_sound(SOUND_BOUNCE);
    mel_music_stop();
    d->travel_song = SONG_WRECK;
    mel_music_play(d->travel_song);
}

// [DR-1.0.1 #233] TA-1.0.1.8 §4.4, AD-7, AD-17, AD-18 (GD-1.0.1 PD-53, AC-32, RL-1, RL-4; CP_233
// D-8, F-4, F-9): one frame of the wreck, k = enemy_destroyed / 4 (zero-extended). k 9 (frames
// 36-39) ends the fight (collide_wreck_end) with no draw; else frame 1 starts it
// (collide_wreck_start), and every frame draws image k with saving off (g_drawbuf_erase_enabled
// left 0) centred on the wreck's point (16-bit: x - width / 2, y - height / 2, the header's words
// unsigned) and counts the frame (8-bit). AD-17 (c): k 10 or more (the tick sets 1, each call adds
// 1, 36 ends) is FATAL_PORT before any step; AD-17 (a): a NULL image k (a load during the wreck
// reloads only image 0: CP_233 R-2) is FATAL_PORT before its header is read.
// Original: SF3 enemy_destroyed_update (CODE_0FC6:26C3)
void enemy_destroyed_update(void)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &g_world.dgroup;
    int k = d->enemy_destroyed / WRECK_FRAMES;
    if (k > WRECK_END) {
        proc_fatal(FATAL_PORT, 0, "enemy_destroyed_update");
    }
    if (k == WRECK_END) {
        collide_wreck_end(d, &g_world.game);
        return;
    }
    if (d->enemy_destroyed == 1) {
        collide_wreck_start(d);
    }
    g_drawbuf_erase_enabled = 0;
    uint8_t *img = g_sf3.enemy_ship_images[k];
    if (img == NULL) {
        proc_fatal(FATAL_PORT, 0, "enemy_destroyed_update");
    }
    uint16_t half_w = (uint16_t)(collide_u16(img, MSH_WIDTH) >> 1);
    uint16_t half_h = (uint16_t)(collide_u16(img, MSH_HEIGHT) >> 1);
    msh_draw(img, collide_s16((uint16_t)((uint16_t)d->enemy_wreck_x - half_w)),
             collide_s16((uint16_t)((uint16_t)d->enemy_wreck_y - half_h)));
    d->enemy_destroyed = (uint8_t)(d->enemy_destroyed + 1u);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
