// [DR-1.0.1 #229] game/space: the fight's step and its drawers (TA-1.0.1.8 §4.1, §4.4, §5, §12
// seam 3, AD-1, AD-4, AD-17, AD-19; GD-1.0.1 RL-1, RL-8, PD-75, Q-15, §13 "Ship combat"; IP-1.0.1.8
// T-3.2; coding plan CP_229 D-1, D-4, D-5): combat_tick, weapons_reload_update and
// space_pos_within, rule functions on a caller's World, scene state and stream (TA-1.0.1.8 §4.4,
// AD-4), and small_arms_draw and enemy_small_arms_draw, which draw from g_world (§12 seam 3).
// SJ_decomp src/sf3/CODE_04E5.c, CODE_0FC6.c and SF3's disassembly (linear 156EF-1597A,
// 20994-20A0A, 2294C-22F81, 23DAC-23E6B); docs/game/sf3-travel.md "Combat (the resident part)";
// docs/game/sf3-combat.md "Drawing the fight", "weapons_reload_update", "Quirks". T-3.3 and T-3.4
// add their functions here.
// [DR-1.0.1 #230] T-3.3 adds our orders, fire_weapons and grapple_enemy (TA-1.0.1.8 §4.1, §4.4,
// §12 seam 3, AD-17; GD-1.0.1 RL-1, RL-4, RL-8, PD-69, Q-15, §13 "Ship combat"; coding plan CP_230
// D-1, D-4), with the twelve strings only they read: both print, so they read g_world, g_party and
// g_prefs and draw from g_rand. SF3's disassembly (linear 1D4BB-1E0EE); docs/game/sf3-combat.md
// "Orders: fire, small arms, grapple", "Quirks".
// [DR-1.0.1 #231] T-3.4 adds the enemy's AI and fire (TA-1.0.1.8 §4.1, §4.4, §4.7, §12 seams 3 and
// 8, AD-5, AD-7, AD-14, AD-17, AD-18; GD-1.0.1 RL-1, RL-4, RL-5, RL-8, RL-19, PD-13, PD-25, PD-53,
// Q-15, §13 "Ship combat"; coding plan CP_231 D-2 to D-6, D-10): combat_ai_update, which prints and
// saves, so it reads g_world, g_party, g_sf3 and g_prefs and draws from g_rand; the port-only
// combat_ai_update_decide, the AI seam's decision on a caller's view and stream (TA-1.0.1 §4.5);
// enemy_fire_weapons, which prints; with the strings and the position names only they read. SF3's
// disassembly (linear 16CC5-17DAD, 22F82-237BF); docs/game/sf3-travel.md "Combat (the resident
// part)", docs/game/sf3-combat.md "The enemy's fire", "Quirks"; docs/game/sf3-outcomes.md (story
// stage 9). Neither original draws an image (TA-1.0.1 AD-18): the finale's box is C3's layer.
#include "game/space/space.h"
#include "space_internal.h"

#include "audio/audio.h"
#include "engine/draw/draw.h"
#include "engine/files/files.h"
#include "engine/gui/gui.h"
#include "engine/proc/proc.h"
#include "engine/text/text.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"
#include "persist/persist.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// [DR-1.0.1 #230] Every buffer call below is bounded; the analyzer asks for Annex K's _s functions,
// which are not portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// The step's records and limits (CP_229 F-1): 10 shots a side, 25 small arms a side, 10 effects;
// a shot farther than 4700 stops; an effect lasts 9 frames; the enemy's fire burns every 10
// seconds (60 to the minute).
enum {
    SHOTS = 10,
    SMALL_ARMS = 25,
    EFFECTS = 10,
    SHOT_RANGE = 4700,
    EFFECT_FRAMES = 9,
    FIRE_PERIOD = 10,
    SECONDS_PER_MINUTE = 60,
    WEAPONS = 10
};

_Static_assert(sizeof g_world.dgroup.shots / sizeof g_world.dgroup.shots[0] == SHOTS, "1752");
_Static_assert(sizeof g_world.dgroup.shot_dist / sizeof g_world.dgroup.shot_dist[0] == SHOTS,
               "6B22");
_Static_assert(sizeof g_world.dgroup.small_arms / sizeof g_world.dgroup.small_arms[0] == SMALL_ARMS,
               "104A");
_Static_assert(sizeof g_world.dgroup.effects / sizeof g_world.dgroup.effects[0] == EFFECTS, "190A");

// The enemy's helm order (CP_229 F-1): enemy_helm + 50h indexes the jump table at 1597B; 0 slower,
// 3 to starboard, 5 to port, 8 faster; 1, 2, 4, 6, 7 and above 8 idle.
enum { HELM_BIAS = 0x50, HELM_SLOWER = 0, HELM_RIGHT = 3, HELM_LEFT = 5, HELM_FASTER = 8 };

// The drawers (CP_229 F-5): a small arm farther than 1000 stops; nearer than 400 the vector is
// pushed out by 21, 31, ...; drawn deeper than 165, the column 100 X / Z + 58h within 8-A7h, on row
// y + 41h; the angles (1024 to the circle) and the fixed point (4096 is 1.0).
enum {
    ARMS_RANGE = 1000,
    NEAR_THRESHOLD = 400,
    PUSH_FIRST = 21,
    PUSH_STEP = 10,
    FAR_THRESHOLD = 165,
    SCREEN_SCALE = 100,
    COLUMN_X0 = 0x58,
    VIEW_COL_FIRST = 8,
    VIEW_COL_LAST = 0xA7,
    ROW_Y0 = 0x41,
    ANGLE_FULL = 0x400,
    ANGLE_MASK = 0x3FF,
    FIX_SHIFT = 12
};

// The 16- and 32-bit wraps the original's registers make, without an implementation-defined
// conversion (CODE_GUIDELINE; as sf3_view.c's).
static int16_t combat_s16(uint16_t v)
{
    return v < 0x8000u ? (int16_t)v : (int16_t)((int32_t)v - 0x10000);
}

static int8_t combat_s8(uint8_t v) { return v < 0x80u ? (int8_t)v : (int8_t)((int16_t)v - 0x100); }

static int32_t combat_s32(uint32_t v) { return v < 0x80000000u ? (int32_t)v : -(int32_t)~v - 1; }

static int32_t combat_add(int32_t a, int32_t b) { return combat_s32((uint32_t)a + (uint32_t)b); }

static int32_t combat_sub(int32_t a, int32_t b) { return combat_s32((uint32_t)a - (uint32_t)b); }

// LXMUL@: the low 32 bits of the product.
static int32_t combat_mul(int32_t a, int32_t b) { return combat_s32((uint32_t)a * (uint32_t)b); }

// LXRSH@ by 12: arithmetic, rounding down, on the unsigned bits (no implementation-defined shift).
static int32_t combat_sar12(int32_t v)
{
    uint32_t u = (uint32_t)v;
    uint32_t r = (u >> FIX_SHIFT) | ((u & 0x80000000u) != 0u ? 0xFFF00000u : 0u);
    return combat_s32(r);
}

// The original's isqrt_long of the 32-bit wrapped sum of LXMUL's squares, as a signed long (at
// most 65535).
static int32_t combat_dist(int32_t dx, int32_t dy)
{
    return combat_s32(isqrt_long((uint32_t)dx * (uint32_t)dx + (uint32_t)dy * (uint32_t)dy));
}

// CP_229 F-1: a small arm moved by space_object_move through a local object holding its first
// four fields (pos, speed, heading, spelljamming: the only ones the step reads), its pos written
// back; the 36-byte record is never read as a 44-byte object.
static void combat_arms_move(SMALL_ARMS_SHOT *arms)
{
    SPACE_OBJECT obj = {0};
    obj.pos = arms->pos;
    obj.speed = arms->speed;
    obj.heading = arms->heading;
    obj.spelljamming = arms->spelljamming;
    space_object_move(&obj);
    arms->pos = obj.pos;
}

// CP_229 F-1: one side's shots: farther than 4700 (signed 32-bit) stopped, else a moving one moved.
static void combat_shots_move(SPACE_OBJECT *shots, const int32_t *dist)
{
    for (int i = 0; i < SHOTS; i++) {
        if (dist[i] > SHOT_RANGE) {
            shots[i].speed = 0;
        } else if (shots[i].speed != 0) {
            space_object_move(&shots[i]);
        }
    }
}

// TA-1.0.1.8 §4.4's rule function (CP_229 F-1, F-8): the fight's step on w. Our 10 shots, then the
// enemy's: beyond 4700 (shot_dist, enemy_shot_dist) stopped, else a moving one moved. The enemy's
// 25 small arms: a moving one moved, then its y below enemy_sprite_top (signed 16-bit) + 1
// (GD:PD-75's reader, TA-1.0.1.8 AD-19). Ours: a moving one moved, then its y - 1 while not y_end,
// at most twice (16-bit). On an odd frame_count each active effect's frame + 1 (16-bit), at 9
// inactive. With the enemy's fire burning and more than 10 seconds since its last burn ((minute -
// enemy_fire_minute) x 60 + (second's low word - enemy_fire_second), the bytes zero-extended,
// 16-bit, signed): the burn's minute and second the clock's low bytes, the fire + 1, the enemy's
// hull less the fire (sign-extended), the fire less enemy_spare_crew's low byte, below 0 none.
// Last the enemy's helm order: enemy_helm + 50h as an unsigned word, 0 enemy_helm_slower, 3
// enemy_helm_turn_right, 5 enemy_helm_turn_left, 8 enemy_helm_faster, any other enemy_helm_idle.
// Draws only through the faster and slower helm, on rng (GD:RL-8).
// Original: SF3 combat_tick (CODE_04E5:087F)
void combat_tick(World *w, Sf3SceneState *s, BorlandRand *rng)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &w->dgroup;
    SF3_GAME *g = &w->game;
    combat_shots_move(d->shots, d->shot_dist);
    combat_shots_move(d->enemy_shots, d->enemy_shot_dist);
    for (int i = 0; i < SMALL_ARMS; i++) {
        SMALL_ARMS_SHOT *arms = &d->enemy_small_arms[i];
        if (arms->speed == 0) {
            continue;
        }
        combat_arms_move(arms);
        if (arms->y < d->enemy_sprite_top) {
            arms->y = (int16_t)(arms->y + 1);
        }
    }
    for (int i = 0; i < SMALL_ARMS; i++) {
        SMALL_ARMS_SHOT *arms = &d->small_arms[i];
        if (arms->speed == 0) {
            continue;
        }
        combat_arms_move(arms);
        for (int k = 0; k < 2 && arms->y != arms->y_end; k++) {
            arms->y = combat_s16((uint16_t)((uint16_t)arms->y - 1u));
        }
    }
    if ((d->frame_count & 1u) != 0) {
        for (int i = 0; i < EFFECTS; i++) {
            SPACE_OBJECT *fx = &d->effects[i];
            if (fx->active == 0) {
                continue;
            }
            fx->frame = combat_s16((uint16_t)((uint16_t)fx->frame + 1u));
            if (fx->frame == EFFECT_FRAMES) {
                fx->active = 0;
            }
        }
    }
    if (g->enemy_fire != 0) {
        uint16_t minutes = (uint16_t)((uint16_t)d->minute - d->enemy_fire_minute);
        uint16_t seconds = (uint16_t)((uint16_t)(uint32_t)d->second - d->enemy_fire_second);
        if (combat_s16((uint16_t)(minutes * SECONDS_PER_MINUTE + seconds)) > FIRE_PERIOD) {
            d->enemy_fire_minute = (uint8_t)(uint16_t)d->minute;
            d->enemy_fire_second = (uint8_t)(uint32_t)d->second;
            g->enemy_fire = combat_s8((uint8_t)((uint8_t)g->enemy_fire + 1u));
            g->enemy.hull =
                combat_s16((uint16_t)((uint16_t)g->enemy.hull - (uint16_t)g->enemy_fire));
            g->enemy_fire = combat_s8(
                (uint8_t)((uint8_t)g->enemy_fire - (uint8_t)w->enemy_crew.enemy_spare_crew));
            if (g->enemy_fire < 0) {
                g->enemy_fire = 0;
            }
        }
    }
    switch ((uint16_t)((uint16_t)g->enemy_helm + HELM_BIAS)) {
    case HELM_SLOWER:
        enemy_helm_slower(w, rng);
        break;
    case HELM_RIGHT:
        enemy_helm_turn_right(w, s);
        break;
    case HELM_LEFT:
        enemy_helm_turn_left(w, s);
        break;
    case HELM_FASTER:
        enemy_helm_faster(w, rng);
        break;
    default:
        enemy_helm_idle(w, s);
        break;
    }
}

// TA-1.0.1.8 §4.4's rule function (CP_229 F-2): each of the 10 weapons with an id and charges is
// ready (flags bit 7) once reload + timers[i] (both bytes signed, 16-bit) is below the seconds
// since it fired: (minute - fired_min) x 60 + (second's low word - fired_sec), the bytes signed,
// 16-bit, compared signed. The hour is not counted, so a weapon fired late in one hour waits in the
// next until the minutes pass fired_min again (GD:RL-1; sf3-combat.md "Quirks"). No draw. Original:
// SF3 weapons_reload_update (CODE_0FC6:0994)
void weapons_reload_update(World *w, ITEM *weapons, uint8_t *timers)
{
    SJ_TRACE_FN();
    const WorldDgroup *d = &w->dgroup;
    for (int i = 0; i < WEAPONS; i++) {
        ITEM *it = &weapons[i];
        if (it->id == 0 || it->charges == 0) {
            continue;
        }
        uint16_t minutes = (uint16_t)((uint16_t)d->minute - (uint16_t)(int16_t)it->fired_min);
        uint16_t seconds =
            (uint16_t)((uint16_t)(uint32_t)d->second - (uint16_t)(int16_t)it->fired_sec);
        int16_t elapsed = combat_s16((uint16_t)(minutes * SECONDS_PER_MINUTE + seconds));
        int16_t wait = (int16_t)(combat_s8(it->reload) + combat_s8(timers[i]));
        if (wait < elapsed) {
            it->flags = (uint16_t)(it->flags | 0x80u);
        }
    }
}

// TA-1.0.1.8 §4.4's rule function (CP_229 F-3): 1 when pos's x and y are both strictly within
// r = (int16)(radius + 2), sign-extended, of center's: cx - r < px < cx + r and cy - r < py < cy +
// r, each bound a wrapping 32-bit sum, each comparison signed; else 0. The cells and system squares
// are not compared: an object at the same in-cell x, y of another cell touches (GD §13 "Shots touch
// across cells"). Writes nothing, no draw.
// Original: SF3 space_pos_within (CODE_0FC6:3DAC)
int16_t space_pos_within(SPACE_POS *pos, SPACE_POS *center, int16_t radius)
{
    SJ_TRACE_FN();
    int32_t r = combat_s16((uint16_t)((uint16_t)radius + 2u));
    if (combat_sub(center->x, r) < pos->x && pos->x < combat_add(center->x, r) &&
        combat_sub(center->y, r) < pos->y && pos->y < combat_add(center->y, r)) {
        return 1;
    }
    return 0;
}

// [DR-1.0.1 #230] The orders' strings (GLOBALS.tsv; SF3.bin), this file their only reader (CP_230
// D-1).
SPACE_STRING(str_small_arms_away_fmt, 26, "%d SMALL ARMS AWAY, Cap'n");        /* 08D4 */
SPACE_STRING(str_one_small_arms_away, 28, "ONE SMALL ARMS AWAY, CAP'N.");      /* 08EE */
SPACE_STRING(str_weapons_away, 21, "WEAPONS AWAY, CAP'N.");                    /* 090A */
SPACE_STRING(str_small_arms_hits_fmt, 33, "%d ENEMY CREW HIT BY SMALL ARMS."); /* 091F */
SPACE_STRING(str_no_weapons_ready, 32, "SORRY, CAP'N, NO WEAPONS READY.");     /* 0940 */
SPACE_STRING(str_already_looted, 26, "ALREADY LOOTED THAT SHIP.");             /* 0960 */
SPACE_STRING(str_grappled, 11, "GRAPPLED!!");                                  /* 097A */
SPACE_STRING(str_grapple_failed, 33, "GRAPPLING ATTEMPT FAILED, CAP'N.");      /* 0985 */
SPACE_STRING(str_lines_grappled_fmt, 30, "ONLY %d OF %d LINES GRAPPLED.");     /* 09A6 */
SPACE_STRING(str_too_far_to_grapple, 32, "TOO FAR AWAY TO GRAPPLE, CAP'N.");   /* 09C4 */
SPACE_STRING(str_crew_fighting_fire, 28, "CREW BUSY PUTTING OUT FIRE!");       /* 09E4 */
SPACE_STRING(str_no_crew_to_grapple, 30, "NO CREW AVAILABLE TO GRAPPLE.");     /* 0A00 */

// [DR-1.0.1 #230] The fight's start (CP_230 F-1): the enemy out of the fight (tactic 6), the
// hostility's floor and the roll above it, the combat song.
enum { TACTIC_OUT = 6, HOSTILITY_FLOOR = 66, HOSTILITY_ROLLS = 30, SONG_COMBAT = 2 };

// [DR-1.0.1 #230] The draws' divisor (r x k / 8000h); the d20's faces and its sure face.
enum { RAND_RANGE = 0x8000, D20 = 20, D20_SURE = 19 };

// [DR-1.0.1 #230] The weapon walk and the shot (CP_230 F-2, F-3): a weapon loaded (flags bit 6) and
// ready (bit 7), the ready bit cleared after the shot; the shot's speed, size, kind and +20h word.
enum {
    FLAG_LOADED = 0x40,
    FLAG_READY = 0x80,
    FLAG_FIRED_MASK = 0xFF7F,
    SHOT_SPEED = 16,
    SHOT_SIZE = 1400,
    SHOT_KIND = 5,
    SHOT_UNKNOWN_20 = 2
};

// [DR-1.0.1 #230] The hit number (CP_230 F-4): the base 10 the AC or gunnery is taken from; the
// enemy's netting (options bit 3) and its + 3; the modes, crew 1 and weapons 3; the bands' steps
// (beyond range[2] + 5, beyond range[1] + 1, each twice in mode 1; within range[0] - 2, within its
// half - 3 and - 3 more for a ship at rest); mode 3's + 10 and its floor 7.
enum {
    HIT_BASE = 10,
    NETTING = 0x08,
    NETTING_BONUS = 3,
    MODE_CREW = 1,
    MODE_WEAPONS = 3,
    BAND_FAR = 5,
    BAND_MID = 1,
    BAND_NEAR = 2,
    BAND_CLOSE = 3,
    WEAPONS_BONUS = 10,
    WEAPONS_FLOOR = 7
};

// [DR-1.0.1 #230] A miss (CP_230 F-5): turned 35 + 0-39, minus below 50 of 100, else plus.
enum { MISS_MIN = 35, MISS_ROLLS = 40, SIDE_ROLLS = 100, SIDE_MINUS = 50 };

// [DR-1.0.1 #230] The small arms (CP_230 F-6-F-8): within 1000; at x, y + 0-19 - 10; colour 16 +
// 0-15; speed 12; row 44h, the end at most 45; no hit roll against the citadel (kind 6).
enum {
    ORDER_ARMS_RANGE = 1000,
    ARMS_SPREAD = 20,
    ARMS_HALF = 10,
    ARMS_COLOR = 16,
    ARMS_COLORS = 16,
    ARMS_SPEED = 12,
    ARMS_ROW = 0x44,
    ARMS_ROW_END = 45,
    KIND_CITADEL = 6
};

// [DR-1.0.1 #230] The lines, the box and the sounds (CP_230 F-9, F-10): the lines' colour 14h,
// the looted box's 20h; sound 4 (fire) and 3 (grapple) at 6000, 6001; the looted bit; the grapple's
// range 225 and the need's divisor 10; combat_state 2 (grappled).
enum {
    COLOR_LINE = 0x14,
    COLOR_BOX = 0x20,
    SOUND_FIRE = 4,
    SOUND_GRAPPLE = 3,
    SOUND_VOLUME = 6000,
    SOUND_PAN = 6001,
    FLAG_LOOTED = 0x01,
    GRAPPLE_RANGE = 225,
    LINE_DIVISOR = 10,
    STATE_GRAPPLED = 2
};

// [DR-1.0.1 #230] A roll of 0 to k - 1 (or k + 1 to 0 for a negative k) from a draw: r x k / 8000h,
// C's truncating division as LDIV@'s.
static int16_t combat_scale(int16_t r, int32_t k) { return (int16_t)((int32_t)r * k / RAND_RANGE); }

// [DR-1.0.1 #230] Every draw is written in the order's own body, so that a trace build's rand.tsv
// names it (TA-1.0.1.1 §4.6: the caller's __func__; brand.h; as sf3_particles.c's PARTICLE_ROLL).
#define COMBAT_ROLL(k) combat_scale(brand_rand(rng), (k))

// [DR-1.0.1 #230] CP_230 F-1: the fight's start unless the enemy is out of it (tactic 6): the
// combat song (the music stopped when another played), enemy_tactic 0, a hostility below 66
// (signed) raised to 66 + 0-29 (one draw), fight_started. A macro for the draw's name, expanded in
// both orders' bodies.
#define COMBAT_FIGHT_START(d, g)                                                                   \
    do {                                                                                           \
        if ((g)->enemy_tactic != TACTIC_OUT) {                                                     \
            if ((d)->travel_song != SONG_COMBAT) {                                                 \
                mel_music_stop();                                                                  \
                (d)->travel_song = SONG_COMBAT;                                                    \
            }                                                                                      \
            (g)->enemy_tactic = 0;                                                                 \
            if ((g)->hostility < HOSTILITY_FLOOR) {                                                \
                (g)->hostility = (int16_t)(HOSTILITY_FLOOR + COMBAT_ROLL(HOSTILITY_ROLLS));        \
            }                                                                                      \
            (g)->fight_started = 1;                                                                \
        }                                                                                          \
    } while (0)

// [DR-1.0.1 #230] SAR by 1 of a 16-bit word: arithmetic, on the unsigned bits.
static int16_t combat_half(int16_t v)
{
    uint16_t u = (uint16_t)v;
    return combat_s16((uint16_t)((u >> 1) | (u & 0x8000u)));
}

// [DR-1.0.1 #230] [DR-1.0.1 #231] CP_230 F-4 (CP_231 D-6: shared with the enemy's volley, F-12):
// the number a shot's d20 must reach, from the firing weapon's item and the target mode of slot,
// the slot of the shot's index (GD §13), against the target ship with its crew's crew_ac and its
// speed. Mode 1 (the crew): ship_hit - (10 - crew_ac), both bytes signed, + 3 against the target's
// netting; otherwise ship_hit - (10 - the target's gunnery), the gunnery unsigned. Each range word
// sign-extended against dist, signed 32-bit: beyond range[2] + 5, beyond range[1] + 1 (each twice
// in mode 1); else within range[0] - 2, and within range[0] >> 1 (arithmetic) - 3, - 3 more with
// target_speed 0. Mode 3 (the weapons): + 10, at least 7. No value leaves 16 bits.
static int16_t combat_hit_number(const ITEM *item, const SHIP_SLOT *slot, int8_t crew_ac,
                                 const SHIP *target, int32_t dist, int16_t target_speed)
{
    bool crew = slot->mode == MODE_CREW;
    int16_t n = 0;
    if (crew) {
        n = (int16_t)(item->ship_hit - (HIT_BASE - crew_ac));
        if ((target->options & NETTING) != 0) {
            n = (int16_t)(n + NETTING_BONUS);
        }
    } else {
        n = (int16_t)(item->ship_hit - (HIT_BASE - target->gunnery));
    }
    if (dist > item->range[2]) {
        n = (int16_t)(n + (crew ? 2 * BAND_FAR : BAND_FAR));
    } else if (dist > item->range[1]) {
        n = (int16_t)(n + (crew ? 2 * BAND_MID : BAND_MID));
    } else {
        if (dist < item->range[0]) {
            n = (int16_t)(n - BAND_NEAR);
        }
        if (dist < combat_half(item->range[0])) {
            n = (int16_t)(n - (target_speed == 0 ? 2 * BAND_CLOSE : BAND_CLOSE));
        }
    }
    if (slot->mode == MODE_WEAPONS) {
        n = (int16_t)(n + WEAPONS_BONUS);
        if (n < WEAPONS_FLOOR) {
            n = WEAPONS_FLOOR;
        }
    }
    return n;
}

// [DR-1.0.1 #230] [DR-1.0.1 #231] CP_230 F-3 (CP_231 D-6: shared with the enemy's volley, F-12):
// shot as weapon fired it from the position from with xy_slot, the slot of the shot's index (GD
// §13): from with x + xy_slot's x and y + its y (sign-extended, wrapping 32-bit), spelljamming 0,
// +20h 2, alt 0, view 0, size 1400, kind 5, frame lob, heading heading, speed 16, unknown_24
// weapon. The active byte is not written.
static void combat_shot_place(SPACE_OBJECT *shot, const SPACE_POS *from, const SHIP_SLOT *xy_slot,
                              int16_t lob, int16_t heading, int16_t weapon)
{
    shot->pos = *from;
    shot->pos.x = combat_add(from->x, xy_slot->x);
    shot->pos.y = combat_add(from->y, xy_slot->y);
    shot->spelljamming = 0;
    shot->unknown_20 = SHOT_UNKNOWN_20;
    shot->alt = 0;
    shot->view = 0;
    shot->size = SHOT_SIZE;
    shot->kind = SHOT_KIND;
    shot->frame = lob;
    shot->heading = heading;
    shot->speed = SHOT_SPEED;
    shot->unknown_24 = weapon;
}

// [DR-1.0.1 #230] CP_230 F-7: a small arm from ship with the drawn offsets dx, dy (0-19) and
// colour: x, y ship's + d - 10 (wrapping 32-bit), the cells and system squares ship's, speed 12,
// spelljamming 0, heading (ship's heading + view) & 3FFh, y 44h, y_end y_end.
static void combat_arms_place(SMALL_ARMS_SHOT *arms, const SPACE_OBJECT *ship, int16_t dx,
                              int16_t dy, int16_t color, int16_t y_end)
{
    arms->pos = ship->pos;
    arms->pos.x = combat_add(combat_add(ship->pos.x, dx), -ARMS_HALF);
    arms->pos.y = combat_add(combat_add(ship->pos.y, dy), -ARMS_HALF);
    arms->color = color;
    arms->speed = ARMS_SPEED;
    arms->spelljamming = 0;
    arms->heading = combat_s16(
        (uint16_t)((uint16_t)((uint16_t)ship->heading + (uint16_t)ship->view) & ANGLE_MASK));
    arms->y = ARMS_ROW;
    arms->y_end = y_end;
}

// [DR-1.0.1 #230] CP_230 F-1-F-9, F-11: the FIRE order on g_world, g_party, g_prefs and g_rand (not
// a rule function: it prints; TA-1.0.1.8 §12 seam 3). The fight's start (COMBAT_FIGHT_START), then
// enemy_tactic_time the frame count, even at tactic 6. Each of the 10 weapons whose slot's group is
// 0 or fire_arc, with an id, charges and flags bits 6 and 7, fires (sound 4 before the first, when
// the sound is on): into the first of the 10 shots at rest, else shot i; shot_dist 0 and the record
// from the slot of the shot's index (GD §13). A d20 of 0, or not 19 and below the hit number from
// that slot's mode, misses: the heading turned 35-74 (minus below 50 of 100, else plus) & 3FFh, the
// active byte kept; otherwise a hit, active 0. Then space_object_move moves shots[i], the weapon's
// index, not the shot placed (GD:RL-1), and the weapon's ready bit is cleared, fired_sec and
// fired_min the clock's low bytes. The small arms, when ready, no fire aboard, switched on, no ram
// order and the enemy within 1000 (signed): their clock stored and ready 0, then for each spare
// crew member below 25 whose small arm is at rest, one placed (three draws); against a ship (not
// the citadel) it hits on a d20 of 19 or at least 2 x max(1, crew_attack - (10 - enemy_crew_ac))
// (GD §13: inverted), and a random enemy crew member (k = r x enemy_crew_count / 8000h) with hp
// above 0 loses 1 + r x enemy_crew_damage / 8000h, the byte signed (GD §13: crew_damage is never
// read). AD-17 (c): k outside the World's 144 entries (GD:PD-69), which the shipped game never
// forms, is FATAL_PORT "fire_weapons" before the read. The lines in 14h: none fired, "SORRY, CAP'N,
// NO WEAPONS READY."; else the small arms' count line, "WEAPONS AWAY, CAP'N." and the hits' line,
// each when non-zero. Draws: the start's, per weapon 1 (+ 2 on a miss), per small arm 3 (+ 1
// against a ship, + 1 on a hit, + 1 at a living member). Original: SF3 fire_weapons
// (CODE_0BC5:182B)
void fire_weapons(void)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &g_world.dgroup;
    SF3_GAME *g = &g_world.game;
    BorlandRand *rng = &g_rand;
    SPACE_OBJECT *ship = &d->ship_obj;
    COMBAT_FIGHT_START(d, g);
    g->enemy_tactic_time = combat_s32(d->frame_count);
    int16_t fired = 0;
    int16_t arms_n = 0;
    int16_t hits = 0;
    bool sounded = false;
    for (int16_t i = 0; i < WEAPONS; i++) {
        uint8_t group = g->ship.slots[i].group;
        ITEM *it = &g->weapons[i];
        if ((group != 0 && group != g->fire_arc) || it->id == 0 || it->charges == 0 ||
            (it->flags & FLAG_LOADED) == 0 || (it->flags & FLAG_READY) == 0) {
            continue;
        }
        if (!sounded) {
            sounded = true;
            if (g_prefs.sound != 0) {
                mel_sound_play(SOUND_FIRE, SOUND_VOLUME, SOUND_PAN);
            }
        }
        fired++;
        int16_t j = 0;
        while (j < SHOTS && d->shots[j].speed != 0) {
            j++;
        }
        if (j == SHOTS) {
            j = i;
        }
        SPACE_OBJECT *shot = &d->shots[j];
        const SHIP_SLOT *slot = &g->ship.slots[j];
        d->shot_dist[j] = 0;
        // [DR-1.0.1 #231] The shared record and hit number (CP_231 D-6).
        combat_shot_place(shot, &ship->pos, slot, slot->lob,
                          combat_s16((uint16_t)((uint16_t)ship->heading + (uint16_t)ship->view)),
                          i);
        int16_t n = combat_hit_number(it, slot, g->enemy_crew_ac, &g->enemy, d->enemy_dist,
                                      d->enemy_obj.speed);
        int16_t r = COMBAT_ROLL(D20);
        if (r != 0 && (r == D20_SURE || r >= n)) {
            shot->active = 0;
        } else {
            uint16_t turn = (uint16_t)(MISS_MIN + COMBAT_ROLL(MISS_ROLLS));
            uint16_t h = (uint16_t)shot->heading;
            h = COMBAT_ROLL(SIDE_ROLLS) < SIDE_MINUS ? (uint16_t)(h - turn) : (uint16_t)(h + turn);
            shot->heading = combat_s16((uint16_t)(h & ANGLE_MASK));
        }
        space_object_move(&d->shots[i]);
        it->flags = (uint16_t)(it->flags & FLAG_FIRED_MASK);
        it->fired_sec = combat_s8((uint8_t)(uint32_t)d->second);
        it->fired_min = combat_s8((uint8_t)(uint16_t)d->minute);
    }
    if (g->small_arms_ready != 0 && g->fire == 0 && g->small_arms_on != 0 && g->ram_order == 0 &&
        d->enemy_dist < ORDER_ARMS_RANGE) {
        g->small_arms_ready = 0;
        g->small_arms_minute = (uint8_t)(uint16_t)d->minute;
        g->small_arms_second = (uint8_t)(uint32_t)d->second;
        for (int16_t i = 0; i < g_party.spare_crew && i < SMALL_ARMS; i++) {
            SMALL_ARMS_SHOT *arms = &d->small_arms[i];
            if (arms->speed != 0) {
                continue;
            }
            int16_t dx = COMBAT_ROLL(ARMS_SPREAD);
            int16_t dy = COMBAT_ROLL(ARMS_SPREAD);
            int16_t color = (int16_t)(ARMS_COLOR + COMBAT_ROLL(ARMS_COLORS));
            int16_t y_end =
                d->view_last_yoffset > ARMS_ROW_END ? (int16_t)ARMS_ROW_END : d->view_last_yoffset;
            combat_arms_place(arms, ship, dx, dy, color, y_end);
            arms_n++;
            if (d->enemy_obj.kind == KIND_CITADEL) {
                continue;
            }
            int16_t n = (int16_t)(g->crew_attack - (HIT_BASE - g->enemy_crew_ac));
            if (n < 1) {
                n = 1;
            }
            n = (int16_t)(n * 2);
            int16_t r = COMBAT_ROLL(D20);
            if (r != D20_SURE && r < n) {
                continue;
            }
            int16_t k = COMBAT_ROLL(g_world.enemy_crew.enemy_crew_count);
            if ((uint16_t)k >= WORLD_ENEMY_CREW_HP_SLOTS) {
                proc_fatal(FATAL_PORT, 0, "fire_weapons");
            }
            int16_t *hp = &g_world.enemy_crew_hp[(uint16_t)k];
            if (*hp > 0) {
                int16_t dmg = (int16_t)(1 + COMBAT_ROLL(combat_s8(g->enemy_crew_damage)));
                *hp = combat_s16((uint16_t)((uint16_t)*hp - (uint16_t)dmg));
                hits++;
            }
        }
    }
    if (fired == 0 && arms_n == 0) {
        textwin_print((char *)str_no_weapons_ready, COLOR_LINE);
        return;
    }
    if (arms_n > 1) {
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_small_arms_away_fmt, (int)arms_n);
        textwin_print(g_sprintf_buf, COLOR_LINE);
    } else if (arms_n == 1) {
        textwin_print((char *)str_one_small_arms_away, COLOR_LINE);
    }
    if (fired != 0) {
        textwin_print((char *)str_weapons_away, COLOR_LINE);
    }
    if (hits != 0) {
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_small_arms_hits_fmt, (int)hits);
        textwin_print(g_sprintf_buf, COLOR_LINE);
    }
}

// [DR-1.0.1 #230] CP_230 F-10, F-11: the GRAPPLE order on g_world, g_party, g_prefs and g_rand (it
// prints; §12 seam 3). A looted ship (game.flags bit 0): the box "ALREADY LOOTED THAT SHIP." in
// 20h, the screen's buttons' dispatcher reset, nothing else. Else the fight's start
// (COMBAT_FIGHT_START; no enemy_tactic_time), the distance d = isqrt_long of the wrapped squares of
// the enemy less our ship in space_pos_common_frame's frame, the need min(both tonnages) / 10
// (signed). No spare crew or a fire aboard: "CREW BUSY PUTTING OUT FIRE!" while burning, else "NO
// CREW AVAILABLE TO GRAPPLE.". Else sound 3 when the sound is on, then d at least 225 (signed):
// "TOO FAR AWAY TO GRAPPLE, CAP'N.". Else each spare crew member's d20 reaching crew_attack - (10 -
// the enemy's gunnery, unsigned) adds a line (8-bit); with the lines (unsigned) at least the need
// "GRAPPLED!!", combat_state 2, both ships' speed 0, enemy_intent and ram_order 0; else "GRAPPLING
// ATTEMPT FAILED, CAP'N." and "ONLY <lines> OF <need> LINES GRAPPLED.", the lines kept. All in 14h.
// Draws: the start's, then one per member grappling. Original: SF3 grapple_enemy (CODE_0BC5:219D)
void grapple_enemy(void)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &g_world.dgroup;
    SF3_GAME *g = &g_world.game;
    BorlandRand *rng = &g_rand;
    if ((g->flags & FLAG_LOOTED) != 0) {
        gui_message_box(str_already_looted, COLOR_BOX, 0, 0);
        (void)gui_dispatch(g_screen_buttons, NULL, NULL, -1);
        return;
    }
    COMBAT_FIGHT_START(d, g);
    int32_t ax = 0;
    int32_t ay = 0;
    int32_t bx = 0;
    int32_t by = 0;
    space_pos_common_frame(&d->ship_obj.pos, &d->enemy_obj.pos, &ax, &ay, &bx, &by);
    int32_t dist = combat_dist(combat_sub(bx, ax), combat_sub(by, ay));
    int16_t tons = g->ship.tonnage > g->enemy.tonnage ? g->enemy.tonnage : g->ship.tonnage;
    int16_t need = (int16_t)(tons / LINE_DIVISOR);
    if (g_party.spare_crew == 0 || g->fire != 0) {
        textwin_print((char *)(g->fire != 0 ? str_crew_fighting_fire : str_no_crew_to_grapple),
                      COLOR_LINE);
        return;
    }
    if (g_prefs.sound != 0) {
        mel_sound_play(SOUND_GRAPPLE, SOUND_VOLUME, SOUND_PAN);
    }
    if (dist >= GRAPPLE_RANGE) {
        textwin_print((char *)str_too_far_to_grapple, COLOR_LINE);
        return;
    }
    int16_t target = (int16_t)(g->crew_attack - (HIT_BASE - g->enemy.gunnery));
    for (int16_t i = 0; i < g_party.spare_crew; i++) {
        if (COMBAT_ROLL(D20) >= target) {
            g->grapple_lines = (uint8_t)(g->grapple_lines + 1u);
        }
    }
    if (g->grapple_lines >= need) {
        textwin_print((char *)str_grappled, COLOR_LINE);
        d->combat_state = STATE_GRAPPLED;
        d->enemy_obj.speed = 0;
        d->ship_obj.speed = 0;
        g->enemy_intent = 0;
        g->ram_order = 0;
        return;
    }
    textwin_print((char *)str_grapple_failed, COLOR_LINE);
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_lines_grappled_fmt, (int)g->grapple_lines,
             (int)need);
    textwin_print(g_sprintf_buf, COLOR_LINE);
}

// [DR-1.0.1 #231] The AI's and the enemy fire's strings (GLOBALS.tsv; SF3.bin). [DR-1.0.1 #241]
// g_position_names (2DD8) and its six strings are space_internal.h's, two readers (CP_241 D-3).
SPACE_STRING(str_crew_dead_fmt, 16, "THE %s IS DEAD!");                            /* 0296 */
SPACE_STRING(str_promoting_fmt, 20, "PROMOTING %s TO %s.");                        /* 02A6 */
SPACE_STRING(str_toril_fn_gsf, 13, "toril_fn.gsf");                                /* 02BA */
SPACE_STRING(str_finale_default_nam, 12, "default.nam");                           /* 02C7 */
SPACE_STRING(str_finale_mode_w, 2, "w");                                           /* 02D3 */
SPACE_STRING(str_toril_fn, 9, "toril_fn");                                         /* 02D5 */
SPACE_STRING(str_crew_killed_small_arms_fmt, 30, "%d CREW KILLED BY SMALL ARMS."); /* 0FDC */

enum { POSITIONS = 6, POSITION_NAME = 17 };
_Static_assert(POSITIONS == BRIDGE_POSITIONS, "2DD8"); // [DR-1.0.1 #241]

// [DR-1.0.1 #231] The tactics (CP_231 F-1, F-3, F-10): 0 attack, 1 close, 2 and 3 talk, 4 the
// patient one's switch, 6 out of the fight, 7 fleeing; the personalities read: 2, 3 and 10 target
// by the crew ratio, 4 by the crews, 0, 1 and 11 flee like 2-4 at their own thresholds.
enum {
    TACTIC_ATTACK = 0,
    TACTIC_CLOSE = 1,
    TACTIC_TALK_A = 2,
    TACTIC_TALK_B = 3,
    TACTIC_PATIENT = 4,
    TACTIC_FLEE = 7,
    PERS_0 = 0,
    PERS_1 = 1,
    PERS_2 = 2,
    PERS_3 = 3,
    PERS_4 = 4,
    PERS_10 = 10,
    PERS_11 = 11
};

// [DR-1.0.1 #231] The steering modes (CP_231 F-1, F-2): 0 toward the bearing, 1 away (+ 200h), 2 a
// quarter off (+ 301h, side 1 + 100h), 3 stop, 4 hold, 5 abeam (+ 1B5h, side 1 + 24Bh), 6 the weave
// (+ 3B5h, side 1 + 4Bh), 7 our heading.
enum {
    STEER_TOWARD = 0,
    STEER_AWAY = 1,
    STEER_QUARTER = 2,
    STEER_STOP = 3,
    STEER_HOLD = 4,
    STEER_ABEAM = 5,
    STEER_WEAVE = 6,
    STEER_OURS = 7,
    OFF_AWAY = 0x200,
    OFF_QUARTER = 0x301,
    OFF_QUARTER_SIDE = 0x100,
    OFF_ABEAM = 0x1B5,
    OFF_ABEAM_SIDE = 0x24B,
    OFF_WEAVE = 0x3B5,
    OFF_WEAVE_SIDE = 0x4B
};

// [DR-1.0.1 #231] The distances (CP_231 F-1, F-3, F-5, F-10): an intent's attack beyond 1700; the
// weave within 350; the bands 700, 650 and 500; the ranges 3000 and 675; the intent's 625; the
// hail's 1000.
enum {
    DIST_INTENT = 1700,
    DIST_WEAVE = 350,
    DIST_FAR = 700,
    DIST_NEAR = 650,
    DIST_CLOSE = 500,
    RANGE_LONG = 3000,
    RANGE_CLOSE = 675,
    DIST_RAM = 625,
    DIST_HAIL = 1000
};

// [DR-1.0.1 #231] The time and the weave (CP_231 F-1): a tactic lasts 2160 frames; the weave's
// side turns after more than 5 seconds.
enum { TACTIC_FRAMES = 2160, WEAVE_SECONDS = 5 };

// [DR-1.0.1 #231] The helm (CP_231 F-2): the dead band 20, the half circle 200h, the window 400h;
// the orders -48h (hold), -4Bh (to port), -4Dh (to starboard), -50h (slower).
enum {
    HELM_DEAD_BAND = 20,
    HELM_HALF = 0x200,
    HELM_WINDOW = 0x400,
    HELM_HOLD = -0x48,
    HELM_PORT = -0x4B,
    HELM_STARBOARD = -0x4D,
    HELM_SLOW = -0x50
};

// [DR-1.0.1 #231] The targets (CP_231 F-3, F-4): the modes 1 (crew), 2 (hull), 3 (weapons); the
// ratio 110 and the d100's 70 and 80; the gunnery's base 20 and the weave's roll of 1024.
enum {
    MODE_HULL = 2,
    PERCENT = 100,
    RATIO_CREW = 110,
    ROLL_WEAPONS = 70,
    ROLL_CREW = 80,
    WEAVE_BASE = 20,
    WEAVE_ROLLS = 1024
};

// [DR-1.0.1 #231] The intent (CP_231 F-5): 1 ram, 2 shear, 3 grapple; the d100's 80 and 75 and the
// ratio 120.
enum {
    INTENT_RAM = 1,
    INTENT_SHEAR = 2,
    INTENT_GRAPPLE = 3,
    ROLL_GRAPPLE = 75,
    RATIO_GRAPPLE = 120
};

// [DR-1.0.1 #231] The crews (CP_231 F-6-F-9): 10 officers, 120 hit-point slots, alive above 1 hp;
// the positions promoted from (0, 2); the lines' colours 0Eh (dead) and 07h (promoting, hailing);
// EASY's speed 8 and the reverse cap 2; the enemy's penalty 1000h + level, its timers 3Ch and + 2
// over at most 5 passes, its maneuver cap 5.
enum {
    OFFICERS = 10,
    CREW_HP_SLOTS = 120,
    HP_ALIVE = 1,
    COLOR_DEAD = 0x0E,
    COLOR_NOTE = 0x07,
    EASY = 0,
    EASY_SPEED = 8,
    REVERSE_MAX = 2,
    ENEMY_PENALTY = 0x1000,
    TIMER_EMPTY = 0x3C,
    TIMER_STEP = 2,
    TIMER_PASSES = 5,
    MANEUVER_MAX = 5
};

_Static_assert(sizeof g_world.game.crew_hp / sizeof g_world.game.crew_hp[0] == CREW_HP_SLOTS,
               "01F2");
_Static_assert(sizeof g_party.crew_positions == POSITIONS, "14A2");

// [DR-1.0.1 #231] The flee test's thresholds (CP_231 F-10): morale and the hull's percentage.
enum {
    FLEE_MORALE_01 = -10,
    FLEE_HULL_01 = 50,
    FLEE_MORALE_2 = -40,
    FLEE_HULL_2 = 5,
    FLEE_MORALE_3 = -10,
    FLEE_HULL_3 = 45,
    FLEE_MORALE_4 = -20,
    FLEE_HULL_4 = 35,
    FLEE_MORALE_11 = 10,
    FLEE_HULL_11 = 60
};

// [DR-1.0.1 #231] The finale (CP_231 F-11): story stage 9; the planet, scale and extra of
// ship_leave_planet; the box's colour 20h; game_over's reason 5; the original's code for a
// DEFAULT.NAM that cannot be made.
enum {
    STAGE_FINALE = 9,
    LEAVE_PLANET = 2,
    LEAVE_SCALE = 2,
    LEAVE_EXTRA = 1,
    FINALE_BOX = 0x20,
    GAME_OVER_FINALE = 5,
    ERROR_FINALE_NAM = 0x938
};

// [DR-1.0.1 #231] The enemy's small arms (CP_231 F-13): within 1000, y 0, their kill line in 04h.
enum { ENEMY_ARMS_RANGE = 1000, ENEMY_ARMS_ROW = 0, COLOR_KILLS = 0x04, DAMAGE_ROLLS = 6 };

// [DR-1.0.1 #231] The empty position's stray reads (CP_231 F-7; TA-1.0.1.8 AD-17 (c), GD:RL-5):
// crew[-1]'s name begins at route[0]'s 14th byte (DGROUP 8A81) and runs through route[1] and
// destination_name; its hp is jam_streaks[1]'s bytes 3-4 (DGROUP 895D).
enum {
    POS_BYTES = 24,
    STRAY_FIRST = 13,
    STRAY_BYTES = 2 * POS_BYTES + 90 - STRAY_FIRST,
    CREW_NAME = 26
};

_Static_assert(sizeof g_world.dgroup.destination_name == 90, "8AA4");
_Static_assert(sizeof g_party.crew[0].name == CREW_NAME, "+12C");

// [DR-1.0.1 #231] The 16-bit absolute value of the original's cwd / xor / sub: -8000h stays -8000h.
static int16_t combat_abs16(int16_t v)
{
    return combat_s16(v < 0 ? (uint16_t)(0u - (uint16_t)v) : (uint16_t)v);
}

// [DR-1.0.1 #231] CP_231 F-2: h within +-400h (while |h| > 400h, + or - 400h, 16-bit).
static int16_t combat_wrap400(int16_t h)
{
    while (combat_abs16(h) > HELM_WINDOW) {
        h = combat_s16(h < 0 ? (uint16_t)((uint16_t)h + HELM_WINDOW)
                             : (uint16_t)((uint16_t)h - HELM_WINDOW));
    }
    return h;
}

// [DR-1.0.1 #231] CP_231 F-2: the helm order for the 16-bit difference h: |h| at most 20 -48h;
// else a negative h + 400h, then above 200h -4Dh, else -4Bh.
static int16_t combat_steer_helm(int16_t h)
{
    if (combat_abs16(h) <= HELM_DEAD_BAND) {
        return HELM_HOLD;
    }
    if (h < 0) {
        h = combat_s16((uint16_t)((uint16_t)h + HELM_WINDOW));
    }
    return h > HELM_HALF ? HELM_STARBOARD : HELM_PORT;
}

// [DR-1.0.1 #231] The 16-bit heading less a target heading.
static int16_t combat_diff(int16_t heading, uint16_t target)
{
    return combat_s16((uint16_t)((uint16_t)heading - target));
}

// [DR-1.0.1 #231] CP_231 F-4, F-5, F-10: (int16)(a x 100) / b, the product cut to 16 bits as the
// original's cwd does, the quotient wrapped (-8000h / -1 is -8000h: CP_150 R-4). b is never 0
// here: the callers' AD-17 (b) guards come first.
static int16_t combat_ratio(int16_t a, int16_t b)
{
    int16_t p = combat_s16((uint16_t)((uint32_t)(uint16_t)a * PERCENT));
    return combat_s16((uint16_t)(uint32_t)((int32_t)p / (int32_t)b));
}

// [DR-1.0.1 #231] CP_231 F-3 (TA-1.0.1.8 AD-17 (c), GD:RL-5): the enemy's weapon n's range[0],
// sign-extended; n 10, one past the array, reads the game block's bytes behind it, pois[0].name[4]
// and [5]. n is at most 10 here (the caller's guard).
static int32_t combat_range_word(const SF3_GAME *g, int n)
{
    if (n < WEAPONS) {
        return g->enemy_weapons[n].range[0];
    }
    const char *name = g->pois[0].name;
    return combat_s16((uint16_t)((uint8_t)name[4] | ((uint16_t)(uint8_t)name[5] << 8)));
}

// [DR-1.0.1 #231] CP_231 F-4: slots 0 to n - 1 of out given mode.
static void combat_modes_set(CombatAiUpdateDecision *out, int n, uint8_t mode)
{
    for (int i = 0; i < n; i++) {
        out->slot_mode[i] = mode;
    }
}

// [DR-1.0.1 #231] CP_231 F-1, F-2: the steering mode m from the intent, the distance and the
// tactic (default 4 hold).
static int combat_steer_mode(const SF3_GAME *g, uint8_t tactic, int32_t dist)
{
    if (g->enemy_intent != 0) {
        return dist < DIST_WEAVE && g->enemy_weave != 0 ? STEER_WEAVE : STEER_TOWARD;
    }
    switch (tactic) {
    case TACTIC_ATTACK:
        if (dist > DIST_FAR) {
            return g->fight_started != 0 ? STEER_WEAVE : STEER_TOWARD;
        }
        if (dist > DIST_NEAR) {
            return g->enemy_type == PERS_4 ? STEER_OURS : STEER_QUARTER;
        }
        return STEER_ABEAM;
    case TACTIC_CLOSE:
        if (dist > DIST_FAR) {
            return STEER_TOWARD;
        }
        return dist > DIST_NEAR ? STEER_QUARTER : STEER_ABEAM;
    case TACTIC_TALK_A:
    case TACTIC_TALK_B:
        if (dist > DIST_FAR) {
            return STEER_TOWARD;
        }
        return dist >= DIST_CLOSE ? STEER_STOP : STEER_AWAY;
    case TACTIC_PATIENT:
        return STEER_AWAY;
    case TACTIC_FLEE:
        return STEER_ABEAM;
    default:
        return STEER_HOLD;
    }
}

// [DR-1.0.1 #231] TA-1.0.1.8 §4.4's AI seam (AD-5; TA-1.0.1 §4.5; CP_231 F-1-F-4, D-3): the
// enemy's decision on view's World, party and scene state, each read only, out written whole.
// F-1: an intent with the enemy beyond 1700 (signed) makes the tactic 0; the steering mode m by
// combat_steer_mode; a tactic time above frame_count (unsigned) becomes frame_count, and a tactic
// other than 6 older than 2160 frames becomes 4 with m 1 and the time now; more than 5 seconds
// (|second - ai_weave_time|, 32-bit, 80000000h staying negative) since the weave's time: the time
// the second, the side turned. F-2: the helm by m on the 16-bit difference of the enemy's heading
// and the bearing plus m's offset (modes 1, 2, 5 and 6 within +-400h; mode 6 adds the weave with an
// intent), mode 7 against our heading: combat_steer_helm; mode 3 -50h while the enemy moves, else
// helm 0 and speed 0; mode 4 helm 0. F-3: in range (tactic 0 or 7 within 3000, 1 within 675, on the
// tactic F-1 leaves) the ten modes 0, c and e our and the enemy's charged weapons among their
// counts, n enemy_weapon_count, R combat_range_word(n). F-4: personalities 2, 3 and 10 with the
// enemy within R: the crew ratio above 110 with no charged weapon of ours and our hull below its
// max targets the crew (1), else a d100 below 70 the weapons (3), else the hull (2), on slots 0 to
// n - 1; then t = 20 - 2 x enemy_level - (10 - our gunnery): a d20 above t weaves (the low byte of
// a roll of 1024), else the weave 0. Personality 4 within R: fewer enemy crew than ours and a d100
// below 80 targets the crew; else more of our charged weapons than its (c nonzero) the weapons.
// Out of range the modes and the weave are view's. AD-17 (b), (c): a weapon_count or
// enemy_weapon_count above 10 in range, and an enemy crew of 0 at the ratio, are FATAL_PORT
// "combat_ai_update_decide" before the counts and the division. The draws are written here so a
// trace build's rand.tsv names this function (CP_231 R-5).
void combat_ai_update_decide(const CombatAiUpdateView *view, BorlandRand *rng,
                             CombatAiUpdateDecision *out)
{
    const World *w = view->w;
    const WorldDgroup *d = &w->dgroup;
    const SF3_GAME *g = &w->game;
    const Sf3SceneState *s = view->s;
    int32_t dist = d->enemy_dist;
    uint8_t tactic = g->enemy_tactic;
    if (g->enemy_intent != 0 && dist > DIST_INTENT) {
        tactic = TACTIC_ATTACK;
    }
    int m = combat_steer_mode(g, tactic, dist);
    uint32_t frame = d->frame_count;
    uint32_t time = (uint32_t)g->enemy_tactic_time;
    if (time > frame) {
        time = frame;
    }
    if (tactic != TACTIC_OUT && frame - time > TACTIC_FRAMES) {
        m = STEER_AWAY;
        tactic = TACTIC_PATIENT;
        time = frame;
    }
    uint8_t side = s->ai_weave_side;
    int32_t weave_time = s->ai_weave_time;
    int32_t gap = combat_sub(d->second, weave_time);
    if (gap < 0) {
        gap = combat_s32(0u - (uint32_t)gap);
    }
    if (gap > WEAVE_SECONDS) {
        weave_time = d->second;
        side = (uint8_t)(side == 0 ? 1 : 0);
    }
    int16_t heading = d->enemy_obj.heading;
    uint16_t bearing = (uint16_t)g->enemy_bearing;
    int16_t helm = 0;
    int16_t speed = d->enemy_obj.speed;
    switch (m) {
    case STEER_TOWARD:
        helm = combat_steer_helm(combat_diff(heading, bearing));
        break;
    case STEER_AWAY:
        helm =
            combat_steer_helm(combat_wrap400(combat_diff(heading, (uint16_t)(bearing + OFF_AWAY))));
        break;
    case STEER_QUARTER:
        helm = combat_steer_helm(combat_wrap400(combat_diff(
            heading, (uint16_t)(bearing + (side != 0 ? OFF_QUARTER_SIDE : OFF_QUARTER)))));
        break;
    case STEER_STOP:
        if (speed > 0) {
            helm = HELM_SLOW;
        } else {
            helm = 0;
            speed = 0;
        }
        break;
    case STEER_ABEAM:
        helm = combat_steer_helm(combat_wrap400(
            combat_diff(heading, (uint16_t)(bearing + (side != 0 ? OFF_ABEAM_SIDE : OFF_ABEAM)))));
        break;
    case STEER_WEAVE: {
        int16_t h =
            combat_diff(heading, (uint16_t)(bearing + (side != 0 ? OFF_WEAVE_SIDE : OFF_WEAVE)));
        if (g->enemy_intent != 0 && g->enemy_weave != 0) {
            h = combat_s16((uint16_t)((uint16_t)h + g->enemy_weave));
        }
        helm = combat_steer_helm(combat_wrap400(h));
        break;
    }
    case STEER_OURS:
        helm = combat_steer_helm(combat_diff(heading, (uint16_t)d->ship_obj.heading));
        break;
    default:
        helm = 0;
        break;
    }
    out->enemy_tactic = tactic;
    out->enemy_tactic_time = time;
    out->ai_weave_side = side;
    out->ai_weave_time = weave_time;
    out->enemy_helm = helm;
    out->enemy_speed = speed;
    for (int i = 0; i < WEAPONS; i++) {
        out->slot_mode[i] = g->enemy.slots[i].mode;
    }
    out->enemy_weave = g->enemy_weave;
    bool in_range = ((tactic == TACTIC_ATTACK || tactic == TACTIC_FLEE) && dist < RANGE_LONG) ||
                    (tactic == TACTIC_CLOSE && dist < RANGE_CLOSE);
    out->in_range = (uint8_t)(in_range ? 1 : 0);
    if (!in_range) {
        return;
    }
    combat_modes_set(out, WEAPONS, 0);
    if (g->weapon_count > WEAPONS || g->enemy_weapon_count > WEAPONS) {
        proc_fatal(FATAL_PORT, 0, "combat_ai_update_decide");
    }
    int c = 0;
    for (int i = 0; i < g->weapon_count; i++) {
        c += g->weapons[i].charges != 0 ? 1 : 0;
    }
    int e = 0;
    for (int i = 0; i < g->enemy_weapon_count; i++) {
        e += g->enemy_weapons[i].charges != 0 ? 1 : 0;
    }
    int n = g->enemy_weapon_count;
    uint8_t pers = g->enemy_type;
    int16_t enemy_alive = w->enemy_crew.enemy_crew_alive;
    if (pers == PERS_2 || pers == PERS_3 || pers == PERS_10) {
        if (dist < combat_range_word(g, n)) {
            if (enemy_alive == 0) {
                proc_fatal(FATAL_PORT, 0, "combat_ai_update_decide");
            }
            int16_t q = combat_ratio(view->party->crew_alive, enemy_alive);
            if (q > RATIO_CREW && c == 0 && g->ship.hull < g->ship.hull_max) {
                combat_modes_set(out, n, MODE_CREW);
            } else {
                combat_modes_set(
                    out, n,
                    (uint8_t)(COMBAT_ROLL(PERCENT) < ROLL_WEAPONS ? MODE_WEAPONS : MODE_HULL));
            }
        }
        int16_t t = (int16_t)(WEAVE_BASE - 2 * (int16_t)w->enemy_crew.enemy_level -
                              (HIT_BASE - (int16_t)g->ship.gunnery));
        if (t < COMBAT_ROLL(D20)) {
            out->enemy_weave = (uint8_t)((uint16_t)COMBAT_ROLL(WEAVE_ROLLS) & 0xFFu);
        } else {
            out->enemy_weave = 0;
        }
    } else if (pers == PERS_4) {
        if (dist < combat_range_word(g, n)) {
            if (enemy_alive < view->party->crew_alive && COMBAT_ROLL(PERCENT) < ROLL_CREW) {
                combat_modes_set(out, n, MODE_CREW);
            } else if (c != 0 && c > e) {
                combat_modes_set(out, n, MODE_WEAPONS);
            }
        }
    }
}

// [DR-1.0.1 #231] CP_231 F-7 (TA-1.0.1.8 AD-17 (c), GD:RL-5): the hit points of position id's
// holder, crew[id - 1] (CHR.md: 1-based). An empty position (0) reads crew[-1], the word at DGROUP
// 895D: jam_streaks[1].x's high byte and .y's low byte (signed). An id above 10, which the game
// never forms, is FATAL_PORT "combat_ai_update".
static int16_t combat_holder_hp(uint8_t id)
{
    if (id == 0) {
        const JAM_STREAK *st = &g_world.dgroup.jam_streaks[1];
        return combat_s16((uint16_t)(((uint16_t)st->x >> 8) | (((uint16_t)st->y & 0xFFu) << 8)));
    }
    if (id > OFFICERS) {
        proc_fatal(FATAL_PORT, 0, "combat_ai_update");
    }
    return g_party.crew[id - 1].hp;
}

// [DR-1.0.1 #231] A SPACE_POS's 24 bytes as the .GSF lays them out (little-endian).
static void combat_pos_bytes(const SPACE_POS *p, uint8_t *out)
{
    const int32_t v[6] = {p->x, p->y, p->cell_x, p->cell_y, p->sys_x, p->sys_y};
    for (int k = 0; k < 6; k++) {
        uint32_t u = (uint32_t)v[k];
        for (int b = 0; b < 4; b++) {
            out[k * 4 + b] = (uint8_t)(u >> (8 * b));
        }
    }
}

// [DR-1.0.1 #231] CP_231 F-7: position id's holder's name into out (STRAY_BYTES + 1 bytes),
// NUL-ended: a crew member's 26 bytes up to their NUL (CP_152 D-5); an empty position's crew[-1],
// the bytes from DGROUP 8A81 to the first NUL (route[0] from its 14th byte, route[1],
// destination_name: TA-1.0.1.8 AD-17 (c), GD:RL-5). No NUL there, and an id above 10, are
// FATAL_PORT "combat_ai_update".
static void combat_holder_name(uint8_t id, char *out)
{
    if (id == 0) {
        uint8_t bytes[2 * POS_BYTES + 90];
        combat_pos_bytes(&g_world.dgroup.route[0], bytes);
        combat_pos_bytes(&g_world.dgroup.route[1], bytes + POS_BYTES);
        memcpy(bytes + 2 * POS_BYTES, g_world.dgroup.destination_name, 90);
        for (int k = 0; k < STRAY_BYTES; k++) {
            out[k] = (char)bytes[STRAY_FIRST + k];
            if (out[k] == '\0') {
                return;
            }
        }
        proc_fatal(FATAL_PORT, 0, "combat_ai_update");
    }
    if (id > OFFICERS) {
        proc_fatal(FATAL_PORT, 0, "combat_ai_update");
    }
    memcpy(out, g_party.crew[id - 1].name, CREW_NAME);
    out[CREW_NAME] = '\0';
}

// [DR-1.0.1 #231] CP_231 F-9: the enemy's timers rebuilt when its losses reach the gunners: all 0;
// need the crews of the slots with an item; above gunners, the shortfall taken one at a time across
// the slots' crews (at most 5 passes): a slot reaching 0 waits 3Ch, else + 2.
static void combat_enemy_timers(SF3_GAME *g, int16_t gunners)
{
    uint8_t crew[WEAPONS];
    uint16_t need = 0;
    for (int i = 0; i < WEAPONS; i++) {
        g->enemy_weapon_timers[i] = 0;
        crew[i] = 0;
    }
    for (int i = 0; i < WEAPONS; i++) {
        const SHIP_SLOT *slot = &g->enemy.slots[i];
        if (slot->item != 0) {
            crew[i] = (uint8_t)((uint16_t)slot->crew & 0xFFu);
            need = (uint16_t)(need + (uint16_t)slot->crew);
        }
    }
    if (combat_s16(need) <= gunners) {
        return;
    }
    int16_t shortfall = combat_s16((uint16_t)(need - (uint16_t)gunners));
    for (int pass = 0; shortfall != 0 && pass < TIMER_PASSES; pass++) {
        for (int i = 0; i < WEAPONS && shortfall != 0; i++) {
            if (crew[i] == 0) {
                continue;
            }
            crew[i]--;
            shortfall = combat_s16((uint16_t)((uint16_t)shortfall - 1u));
            if (crew[i] == 0) {
                g->enemy_weapon_timers[i] = TIMER_EMPTY;
            } else {
                g->enemy_weapon_timers[i] = (uint8_t)(g->enemy_weapon_timers[i] + TIMER_STEP);
            }
        }
    }
}

// [DR-1.0.1 #231] CP_231 F-11 (TA-1.0.1.8 §4.7, AD-7, AD-14; GD:RL-19, PD-13, PD-25, PD-53,
// AC-32): story stage 10, our ship out of planet 2's orbit, the sailors' records stored while
// crew_hp[10 + i] still belongs to record i, combat_state and enemy_present 0, "toril_fn.gsf" in
// g_sprintf_buf saved; a 7 shows "SAVE FAILED." (C7:AD-8) and skips the record; else DEFAULT.NAM
// opened "w" (NULL: the original's error_exit(nam_error)) and the 60 bytes of
// persist_nam_encode("toril_fn") written. Then combat_state and enemy_present 1 and game_over(5),
// C11's. [DR-1.0.1 #243] Shared with parley_run as space_finale (space_internal.h; CP_231 R-6,
// CP_243 D-3): combat_ai_update passes 938h, parley_run 33Fh, the two originals' codes (OVL24's
// steps are CODE_04E5's but for that code, and its strings are the same text, read here).
void space_finale(int16_t nam_error)
{
    WorldDgroup *d = &g_world.dgroup;
    d->story_stage = combat_s16((uint16_t)((uint16_t)d->story_stage + 1u));
    ship_leave_planet(&g_world, LEAVE_PLANET, LEAVE_SCALE, LEAVE_EXTRA);
    space_sailors_hp_store(&g_world);
    d->combat_state = 0;
    d->enemy_present = 0;
    memcpy(g_sprintf_buf, str_toril_fn_gsf, sizeof str_toril_fn_gsf);
    if (save_game(g_sprintf_buf) != 0) {
        gui_message_box(str_save_failed, FINALE_BOX, 0, 0);
    } else {
        FILEOBJ *f = file_open(str_finale_default_nam, str_finale_mode_w);
        if (f == NULL) {
            error_exit(nam_error); // [DR-1.0.1 #243]
        }
        memcpy(g_sprintf_buf, str_toril_fn, sizeof str_toril_fn);
        uint8_t nam[PERSIST_NAM_SIZE];
        persist_nam_encode(g_sprintf_buf, nam);
        (void)file_write(f, nam, PERSIST_NAM_SIZE);
        file_close(f);
    }
    d->combat_state = 1;
    d->enemy_present = 1;
    game_over(GAME_OVER_FINALE);
}

// [DR-1.0.1 #231] CP_231 F-6-F-8: our officers' hit points from crew_hp[0-9]; the crew recounted
// (crew_hp above 1); when the count changed: the positions walked (a holder below 1 hp: "THE
// <position> IS DEAD!" in 0Eh, the position emptied; the captain's or the helmsman's then promotes
// the next position's living holder, "PROMOTING <name> TO <position>." in 07h, positions[i] =
// positions[2i] and positions[i + 1] = 0, the code's reading, GD:RL-1), the officers counted; the
// split (gunners, sailing, spare), the ship's crew byte, its speed (EASY: at least 8) and maneuver
// (EASY: 0), reverse_speed_max. Draws only in ship_speed_update.
static void combat_our_crew(BorlandRand *rng)
{
    SF3_GAME *g = &g_world.game;
    PARTY *p = &g_party;
    for (int i = 0; i < OFFICERS; i++) {
        p->crew[i].hp = g->crew_hp[i];
    }
    int16_t k = 0;
    for (int i = 0; i < CREW_HP_SLOTS; i++) {
        k = (int16_t)(k + (g->crew_hp[i] > HP_ALIVE ? 1 : 0));
    }
    if (k == p->crew_alive) {
        return;
    }
    p->crew_alive = k;
    uint8_t *pos = p->crew_positions;
    int16_t officers = 0;
    for (int i = 0; i < POSITIONS; i++) {
        if (combat_holder_hp(pos[i]) < 1) {
            char title[POSITION_NAME];
            memcpy(title, g_position_names[i], strlen(g_position_names[i]) + 1u);
            (void)str_trim_right(title);
            snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_crew_dead_fmt, title);
            textwin_print(g_sprintf_buf, COLOR_DEAD);
            pos[i] = 0;
            if ((i == 2 || i == 0) && combat_holder_hp(pos[i + 1]) > 0) {
                char name[STRAY_BYTES + 1];
                combat_holder_name(pos[i + 1], name);
                snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_promoting_fmt, name, title);
                textwin_print(g_sprintf_buf, COLOR_NOTE);
                pos[i] = pos[2 * i];
                pos[i + 1] = 0;
            }
        }
        if (pos[i] != 0) {
            officers++;
        }
    }
    p->spare_crew = combat_s16((uint16_t)((uint16_t)p->crew_alive - (uint16_t)officers));
    if (p->gunners_needed > p->spare_crew) {
        p->gunners = p->spare_crew;
        p->spare_crew = 0;
    } else {
        p->gunners = p->gunners_needed;
        p->spare_crew = combat_s16((uint16_t)((uint16_t)p->spare_crew - (uint16_t)p->gunners));
    }
    int16_t crew_min = g->ship.crew_min;
    if (crew_min > p->spare_crew) {
        p->sailing_crew = p->spare_crew;
        p->spare_crew = 0;
    } else {
        p->sailing_crew = crew_min;
        p->spare_crew = combat_s16((uint16_t)((uint16_t)p->spare_crew - (uint16_t)crew_min));
    }
    g->ship.crew =
        (uint8_t)((uint16_t)p->spare_crew + (uint16_t)p->gunners + (uint16_t)p->sailing_crew);
    ship_speed_update(p, &g->ship, g->speed_penalty, rng);
    if (g_prefs.difficulty == EASY && combat_s8(g->ship.speed) < EASY_SPEED) {
        g->ship.speed = EASY_SPEED;
    }
    ship_crew_update(&g_world, p, &g->ship, g->maneuver_penalty);
    if (g_prefs.difficulty == EASY) {
        g->ship.maneuver = 0;
    }
    int8_t speed = combat_s8(g->ship.speed);
    g_world.dgroup.reverse_speed_max = (int16_t)(speed > REVERSE_MAX ? REVERSE_MAX : speed);
}

// [DR-1.0.1 #231] CP_231 F-9: the enemy's crew recounted (enemy_crew_hp[0 to count - 1] above 1;
// a count above the World's 144 entries, GD:PD-69, FATAL_PORT "combat_ai_update" before the walk).
// None alive: tactic 6, hostility 0, alive 0. A changed count: the losses off the spare crew, the
// rest off the sailing crew, the rest off the gunners (floor 0) and then the timers rebuilt; the
// enemy's party 0, its speed (penalty 1000h + enemy_level), its maneuver from the base, + 3, 2 or
// 1 for its sailing crew (floor 0) below crew_min / 4, / 2 or crew_min, at most 5 (signed); the
// copies enemy_speed and enemy_maneuver. Draws only in ship_speed_update.
static void combat_enemy_crew(BorlandRand *rng)
{
    SF3_GAME *g = &g_world.game;
    WorldEnemyCrew *ec = &g_world.enemy_crew;
    int16_t count = ec->enemy_crew_count;
    if (count > WORLD_ENEMY_CREW_HP_SLOTS) {
        proc_fatal(FATAL_PORT, 0, "combat_ai_update");
    }
    int16_t k = 0;
    for (int16_t i = 0; i < count; i++) {
        k = (int16_t)(k + (g_world.enemy_crew_hp[i] > HP_ALIVE ? 1 : 0));
    }
    if (k == 0) {
        g->enemy_tactic = TACTIC_OUT;
        g->hostility = 0;
        ec->enemy_crew_alive = 0;
        return;
    }
    if (k == ec->enemy_crew_alive) {
        return;
    }
    int16_t losses = combat_s16((uint16_t)((uint16_t)ec->enemy_crew_alive - (uint16_t)k));
    ec->enemy_crew_alive = k;
    ec->enemy_spare_crew =
        combat_s16((uint16_t)((uint16_t)ec->enemy_spare_crew - (uint16_t)losses));
    if (ec->enemy_spare_crew < 0) {
        int16_t rest = combat_s16((uint16_t)(0u - (uint16_t)ec->enemy_spare_crew));
        ec->enemy_spare_crew = 0;
        ec->enemy_sailing_crew =
            combat_s16((uint16_t)((uint16_t)ec->enemy_sailing_crew - (uint16_t)rest));
        if (ec->enemy_sailing_crew < 0) {
            rest = combat_s16((uint16_t)(0u - (uint16_t)ec->enemy_sailing_crew));
            ec->enemy_sailing_crew = 0;
            ec->enemy_gunners =
                combat_s16((uint16_t)((uint16_t)ec->enemy_gunners - (uint16_t)rest));
            if (ec->enemy_gunners < 0) {
                ec->enemy_gunners = 0;
            }
            combat_enemy_timers(g, ec->enemy_gunners);
        }
    }
    g->enemy.party = 0;
    ship_speed_update(&g_party, &g->enemy, (int16_t)(ENEMY_PENALTY + ec->enemy_level), rng);
    int16_t sailing = ec->enemy_sailing_crew < 0 ? 0 : ec->enemy_sailing_crew;
    int16_t crew_min = g->enemy.crew_min;
    uint8_t man = g->enemy.maneuver_base;
    if ((crew_min >> 2) > sailing) {
        man = (uint8_t)(man + 3u);
    } else if ((crew_min >> 1) > sailing) {
        man = (uint8_t)(man + 2u);
    } else if (crew_min > sailing) {
        man = (uint8_t)(man + 1u);
    }
    if (combat_s8(man) > MANEUVER_MAX) {
        man = MANEUVER_MAX;
    }
    g->enemy.maneuver = man;
    g->enemy_speed = g->enemy.speed;
    g->enemy_maneuver = man;
}

// [DR-1.0.1 #231] CP_231 F-10: whether personality pers flees at morale and the hull's percentage
// pct (5-10 never).
static bool combat_flees(uint8_t pers, int16_t morale, int16_t pct)
{
    switch (pers) {
    case PERS_0:
    case PERS_1:
        return morale < FLEE_MORALE_01 || pct < FLEE_HULL_01;
    case PERS_2:
        return morale < FLEE_MORALE_2 || pct < FLEE_HULL_2;
    case PERS_3:
        return morale < FLEE_MORALE_3 || pct < FLEE_HULL_3;
    case PERS_4:
        return morale < FLEE_MORALE_4 || pct < FLEE_HULL_4;
    case PERS_11:
        return morale < FLEE_MORALE_11 || pct < FLEE_HULL_11;
    default:
        return false;
    }
}

// [DR-1.0.1 #231] TA-1.0.1.8 §4.4's AI bullet (AD-5; CP_231 F-1-F-11, D-4) on g_world, g_party,
// g_sf3, g_prefs and g_rand (not a rule function: it prints and saves; §12 seam 3).
// combat_ai_update_decide once, first; its decision stored: the tactic and its time, the weave's
// side and time (g_sf3), the helm, the enemy's speed, and in range the ten slots' modes and the
// weave. In range (F-5): enemy_fire_weapons, the tactic back to 0 unless fleeing (7), then the
// intent: a ramming ship (ram_type) with no fewer crew than ours beyond 625 rams on a d100 below
// 80; else with no fewer crew, a lower maneuver of ours (signed bytes) beyond 625 shears on a d100
// below 80, an equal or higher one with the crew ratio (enemy x 100 / ours) above 120 grapples on
// a d100 below 75. Our crew (combat_our_crew), the enemy's (combat_enemy_crew). Tactic 6 ends it;
// else the morale (both hulls, crews, levels, attacks doubled, ACs; 16-bit, the bytes signed) and
// p = (int16)(enemy hull x 100) / hull_max; tactic 0 or 1 flees (7) by personality; tactic 2 or 3
// within 1000 (signed) not yet hailed: hailed, "THEY ARE HAILING US." in 07h, and at story stage 9
// the finale. AD-17 (b): our crew 0 at the intent's ratio and a hull_max of 0 are FATAL_PORT
// "combat_ai_update" before the division. Draws (GD:RL-8): the decision's, enemy_fire_weapons', the
// intent's d100, ship_speed_update's.
// Original: SF3 combat_ai_update (CODE_04E5:1E55)
void combat_ai_update(void)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &g_world.dgroup;
    SF3_GAME *g = &g_world.game;
    WorldEnemyCrew *ec = &g_world.enemy_crew;
    BorlandRand *rng = &g_rand;
    CombatAiUpdateView view = {&g_world, &g_party, &g_sf3};
    CombatAiUpdateDecision out;
    combat_ai_update_decide(&view, rng, &out);
    g->enemy_tactic = out.enemy_tactic;
    g->enemy_tactic_time = combat_s32(out.enemy_tactic_time);
    g_sf3.ai_weave_side = out.ai_weave_side;
    g_sf3.ai_weave_time = out.ai_weave_time;
    g->enemy_helm = out.enemy_helm;
    d->enemy_obj.speed = out.enemy_speed;
    if (out.in_range != 0) {
        for (int i = 0; i < WEAPONS; i++) {
            g->enemy.slots[i].mode = out.slot_mode[i];
        }
        g->enemy_weave = out.enemy_weave;
        enemy_fire_weapons();
        if (g->enemy_tactic != TACTIC_FLEE) {
            g->enemy_tactic = TACTIC_ATTACK;
        }
        if (g->enemy.ram_type != 0) {
            if (ec->enemy_crew_alive >= g_party.crew_alive && d->enemy_dist > DIST_RAM &&
                COMBAT_ROLL(PERCENT) < ROLL_CREW) {
                g->enemy_intent = INTENT_RAM;
            }
        } else if (ec->enemy_crew_alive >= g_party.crew_alive) {
            if (combat_s8(g->ship.maneuver) < combat_s8(g->enemy.maneuver)) {
                if (d->enemy_dist > DIST_RAM && COMBAT_ROLL(PERCENT) < ROLL_CREW) {
                    g->enemy_intent = INTENT_SHEAR;
                }
            } else {
                if (g_party.crew_alive == 0) {
                    proc_fatal(FATAL_PORT, 0, "combat_ai_update");
                }
                if (combat_ratio(ec->enemy_crew_alive, g_party.crew_alive) > RATIO_GRAPPLE &&
                    COMBAT_ROLL(PERCENT) < ROLL_GRAPPLE) {
                    g->enemy_intent = INTENT_GRAPPLE;
                }
            }
        }
    }
    combat_our_crew(rng);
    combat_enemy_crew(rng);
    if (g->enemy_tactic == TACTIC_OUT) {
        return;
    }
    uint16_t morale = (uint16_t)((uint16_t)g->enemy.hull - (uint16_t)g->ship.hull);
    morale = (uint16_t)(morale + (uint16_t)ec->enemy_crew_alive - (uint16_t)g_party.crew_alive);
    morale = (uint16_t)(morale + (uint16_t)combat_s8(g->enemy_avg_level) - g_party.avg_level);
    morale = (uint16_t)(morale + 2u * (uint16_t)(g->enemy_crew_attack - g->crew_attack));
    morale = (uint16_t)(morale + (uint16_t)(g->enemy_crew_ac - g->crew_ac));
    g->enemy_morale = combat_s16(morale);
    if (g->enemy.hull_max == 0) {
        proc_fatal(FATAL_PORT, 0, "combat_ai_update");
    }
    int16_t pct = combat_ratio(g->enemy.hull, g->enemy.hull_max);
    if ((g->enemy_tactic == TACTIC_ATTACK || g->enemy_tactic == TACTIC_CLOSE) &&
        combat_flees(g->enemy_type, g->enemy_morale, pct)) {
        g->enemy_tactic = TACTIC_FLEE;
    }
    if ((g->enemy_tactic == TACTIC_TALK_A || g->enemy_tactic == TACTIC_TALK_B) &&
        d->enemy_dist < DIST_HAIL && g->hailed == 0) {
        g->hailed = 1;
        textwin_print((char *)str_hailing_us, COLOR_NOTE);
        if (d->story_stage == STAGE_FINALE) {
            space_finale(ERROR_FINALE_NAM); // [DR-1.0.1 #243]
        }
    }
}

// [DR-1.0.1 #231] CP_231 F-13: an enemy small arm from the enemy at the drawn offsets dx, dy (0-19)
// and colour: x, y the enemy's + d - 10 (wrapping 32-bit), the cells and system squares the
// enemy's, speed 12, y 0, heading enemy_bearing & 3FFh; spelljamming and y_end not written.
static void combat_enemy_arms_place(SMALL_ARMS_SHOT *arms, const SPACE_POS *from, int16_t dx,
                                    int16_t dy, int16_t color, int16_t bearing)
{
    arms->pos = *from;
    arms->pos.x = combat_add(combat_add(from->x, dx), -ARMS_HALF);
    arms->pos.y = combat_add(combat_add(from->y, dy), -ARMS_HALF);
    arms->color = color;
    arms->speed = ARMS_SPEED;
    arms->y = ENEMY_ARMS_ROW;
    arms->heading = combat_s16((uint16_t)((uint16_t)bearing & ANGLE_MASK));
}

// [DR-1.0.1 #231] CP_231 F-12, F-13 (TA-1.0.1.8 §4.4, AD-17; GD §13): the enemy's volley on
// g_world, g_party and g_rand (it prints; §12 seam 3). Each of the 10 weapons whose slot's group is
// 0 or enemy_fire_arc, with an id, charges and flags bits 6 and 7, fires: enemy_fired 1; into the
// first of the enemy's 10 shots at rest, else shot i; enemy_shot_dist 0 and the record from the
// enemy's position with the slot of the shot's index (GD §13), but frame the firing weapon's own
// slot's lob, heading enemy_bearing (unmasked), unknown_24 i; the hit number from the shot's
// slot's mode against our ship (our crew_ac, our netting, our gunnery, our ship's speed in the
// close band). A d20 of 0, or not 19 and below it, misses: the heading turned 35-74 (minus below
// 50 of 100, else plus) & 3FFh, active kept; else active 0. Then space_object_move moves the shot
// placed (unlike ours, GD:RL-1), the weapon's ready bit cleared, fired_sec and fired_min the
// clock's low bytes. The small arms, with no fire aboard (signed), ready, no intent and within
// 1000 (signed): their clock stored and ready 0, then for each of our spare crew below 25 whose
// own small arm rests, the enemy's arm i placed (three draws); it hits on a d20 of 19 or at least 2
// x max(1, enemy_crew_attack - (10 - crew_ac)), and a random member of ours (k = r x
// encounter_crew / 8000h) with hp above 0 loses 1 + roll(6); below 1 a kill. Kills: "<n> CREW
// KILLED BY SMALL ARMS." in 04h. AD-17 (c): k outside crew_hp's 120 words (never formed) is
// FATAL_PORT "enemy_fire_weapons" before the read (CP_164 G-5). Draws: per weapon 1 (+ 2 on a
// miss), per arm 3 (+ 1, + 1 on a hit, + 1 at a living member). The original's two write-only
// counters are not ported.
// Original: SF3 enemy_fire_weapons (CODE_0FC6:2F82)
void enemy_fire_weapons(void)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &g_world.dgroup;
    SF3_GAME *g = &g_world.game;
    BorlandRand *rng = &g_rand;
    for (int16_t i = 0; i < WEAPONS; i++) {
        uint8_t group = g->enemy.slots[i].group;
        ITEM *it = &g->enemy_weapons[i];
        if ((group != 0 && group != g->enemy_fire_arc) || it->id == 0 || it->charges == 0 ||
            (it->flags & FLAG_LOADED) == 0 || (it->flags & FLAG_READY) == 0) {
            continue;
        }
        g->enemy_fired = 1;
        int16_t j = 0;
        while (j < SHOTS && d->enemy_shots[j].speed != 0) {
            j++;
        }
        if (j == SHOTS) {
            j = i;
        }
        SPACE_OBJECT *shot = &d->enemy_shots[j];
        const SHIP_SLOT *slot = &g->enemy.slots[j];
        d->enemy_shot_dist[j] = 0;
        combat_shot_place(shot, &d->enemy_obj.pos, slot, g->enemy.slots[i].lob, g->enemy_bearing,
                          i);
        int16_t n =
            combat_hit_number(it, slot, g->crew_ac, &g->ship, d->enemy_dist, d->ship_obj.speed);
        int16_t r = COMBAT_ROLL(D20);
        if (r != 0 && (r == D20_SURE || r >= n)) {
            shot->active = 0;
        } else {
            uint16_t turn = (uint16_t)(MISS_MIN + COMBAT_ROLL(MISS_ROLLS));
            uint16_t h = (uint16_t)shot->heading;
            h = COMBAT_ROLL(SIDE_ROLLS) < SIDE_MINUS ? (uint16_t)(h - turn) : (uint16_t)(h + turn);
            shot->heading = combat_s16((uint16_t)(h & ANGLE_MASK));
        }
        space_object_move(shot);
        it->flags = (uint16_t)(it->flags & FLAG_FIRED_MASK);
        it->fired_sec = combat_s8((uint8_t)(uint32_t)d->second);
        it->fired_min = combat_s8((uint8_t)(uint16_t)d->minute);
    }
    if (g->enemy_fire != 0 || g->enemy_small_arms_ready == 0 || g->enemy_intent != 0 ||
        d->enemy_dist >= ENEMY_ARMS_RANGE) {
        return;
    }
    g->enemy_small_arms_ready = 0;
    g->enemy_small_arms_minute = (uint8_t)(uint16_t)d->minute;
    g->enemy_small_arms_second = (uint8_t)(uint32_t)d->second;
    int16_t kills = 0;
    for (int16_t i = 0; i < g_party.spare_crew && i < SMALL_ARMS; i++) {
        if (d->small_arms[i].speed != 0) {
            continue;
        }
        int16_t dx = COMBAT_ROLL(ARMS_SPREAD);
        int16_t dy = COMBAT_ROLL(ARMS_SPREAD);
        int16_t color = (int16_t)(ARMS_COLOR + COMBAT_ROLL(ARMS_COLORS));
        combat_enemy_arms_place(&d->enemy_small_arms[i], &d->enemy_obj.pos, dx, dy, color,
                                g->enemy_bearing);
        int16_t n = (int16_t)(g->enemy_crew_attack - (HIT_BASE - g->crew_ac));
        if (n < 1) {
            n = 1;
        }
        n = (int16_t)(n * 2);
        int16_t r = COMBAT_ROLL(D20);
        if (r != D20_SURE && r < n) {
            continue;
        }
        int16_t k = COMBAT_ROLL(g_party.encounter_crew);
        if ((uint16_t)k >= CREW_HP_SLOTS) {
            proc_fatal(FATAL_PORT, 0, "enemy_fire_weapons");
        }
        int16_t *hp = &g->crew_hp[(uint16_t)k];
        if (*hp > 0) {
            int16_t dmg = (int16_t)(1 + COMBAT_ROLL(DAMAGE_ROLLS));
            *hp = combat_s16((uint16_t)((uint16_t)*hp - (uint16_t)dmg));
            if (*hp < 1) {
                kills++;
            }
        }
    }
    if (kills != 0) {
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_crew_killed_small_arms_fmt, (int)kills);
        textwin_print(g_sprintf_buf, COLOR_KILLS);
    }
}

// CP_229 F-5: one side's 25 small arms in the view of g_world's ship, rotated by a = (400h -
// (heading + view)) & 3FFh. A moving one: its offset from the ship in their common frame, d =
// isqrt_long of the wrapped squares; beyond 1000 (signed) it stops, still drawn this frame. X =
// LXRSH(dx cos a, 12) + LXRSH(dy sin a, 12), Z = LXRSH(dy cos a, 12) - LXRSH(dx sin a, 12): each
// product shifted before the sum, unlike view_project_object (CP_162 C-1). Z below 1 nothing;
// nearer than 400 X and Z rescaled from the unscaled pair by m = 21, 31, ... until
// isqrt_long(Z^2 + X^2) reaches 400 (the original's first store of x 11 is overwritten unread); Z
// at most 165 nothing; else the column c = (int16)((int16)LDIV(LXMUL(X, 100), Z) + 58h), within
// 8-A7h one pixel in the record's colour at (c, y + 41h). No image, so no save-under record.
static void combat_arms_draw(SMALL_ARMS_SHOT *arms)
{
    SPACE_OBJECT *ship = &g_world.dgroup.ship_obj;
    uint16_t a =
        (uint16_t)(ANGLE_FULL - (uint16_t)((uint16_t)ship->heading + (uint16_t)ship->view)) &
        ANGLE_MASK;
    int32_t c = fix_cos((int16_t)a);
    int32_t s = fix_sin((int16_t)a);
    for (int i = 0; i < SMALL_ARMS; i++) {
        SMALL_ARMS_SHOT *shot = &arms[i];
        if (shot->speed == 0) {
            continue;
        }
        int32_t ax = 0;
        int32_t ay = 0;
        int32_t bx = 0;
        int32_t by = 0;
        space_pos_common_frame(&ship->pos, &shot->pos, &ax, &ay, &bx, &by);
        int32_t dx = combat_sub(bx, ax);
        int32_t dy = combat_sub(by, ay);
        int32_t dist = combat_dist(dx, dy);
        if (dist > ARMS_RANGE) {
            shot->speed = 0;
        }
        int32_t x = combat_add(combat_sar12(combat_mul(dx, c)), combat_sar12(combat_mul(dy, s)));
        int32_t z = combat_sub(combat_sar12(combat_mul(dy, c)), combat_sar12(combat_mul(dx, s)));
        if (z < 1) {
            continue;
        }
        if (dist < NEAR_THRESHOLD) {
            int32_t x0 = x;
            int32_t z0 = z;
            int32_t m = PUSH_FIRST - PUSH_STEP;
            while (dist < NEAR_THRESHOLD) {
                m += PUSH_STEP;
                z = combat_mul(z0, m);
                x = combat_mul(x0, m);
                dist = combat_dist(x, z);
            }
        }
        if (z <= FAR_THRESHOLD) {
            continue;
        }
        // LDIV@ of a positive divisor: C's truncating division, no 80000000h / -1.
        int16_t q = combat_s16((uint16_t)(uint32_t)(combat_mul(x, SCREEN_SCALE) / z));
        int16_t col = combat_s16((uint16_t)((uint16_t)q + COLUMN_X0));
        if (col < VIEW_COL_FIRST || col > VIEW_COL_LAST) {
            continue;
        }
        gfx_set_color(shot->color);
        gfx_put_pixel(col, combat_s16((uint16_t)((uint16_t)shot->y + ROW_Y0)));
    }
}

// CP_229 F-5, D-4: our 25 small arms (g_world's small_arms) drawn by combat_arms_draw. Not a rule
// function: it draws and reads g_world (TA-1.0.1.8 §12 seam 3). No draw from a stream.
// Original: SF3 small_arms_draw (CODE_0FC6:294C)
void small_arms_draw(void)
{
    SJ_TRACE_FN();
    combat_arms_draw(g_world.dgroup.small_arms);
}

// CP_229 F-5, D-4: the enemy's 25 small arms (enemy_small_arms), drawn exactly as ours.
// Original: SF3 enemy_small_arms_draw (CODE_0FC6:2C67)
void enemy_small_arms_draw(void)
{
    SJ_TRACE_FN();
    combat_arms_draw(g_world.dgroup.enemy_small_arms);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
