// [DR-1.0.1 #223] game/space: the enemy's personality, ship, helm, options and cargo (TA-1.0.1.8
// §4.1, §4.2, §4.3, §4.4, §12 seam 3, AD-1, AD-4, AD-17; GD-1.0.1 RL-1, RL-4, RL-5; IP-1.0.1.8
// T-2.1; coding plan CP_223 D-1 to D-8): enemy_personality_roll, enemy_ship_roll, enemy_helm_roll,
// enemy_ship_options_roll, enemy_cargo_add and enemy_cargo_generate, rule functions on a caller's
// World, scene state, SHIP and stream (TA-1.0.1.8 §4.4), with g_cargo_chance and the two strings
// only these read (TA-1.0.1.8 §4.2). SJ_decomp src/sf3/OVL04.c and SF3's disassembly (linear
// 514A0-530FC, the jump tables at OVL04:0647 and 0B28); docs/game/sf3-encounters.md "The enemy
// ship, its helm and its cargo", "Quirks"; docs/formats/CRG.md, SHI.md.
#include "game/space/space.h"
#include "space_internal.h"

#include "engine/files/files.h"
#include "engine/proc/proc.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"
#include "game/world/world.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// The personalities 0-11, the draws' range 8000h and the percentages' 100.
enum { PERSONALITIES = 12, RAND_RANGE = 0x8000, PERCENT = 100 };

// 1584: the original's 10 entries, then 111 and 112 for personalities 10 and 11, the "op" of
// str_op_crg_enemy behind the table, which the original read past it (GD-1.0.1 RL-5; TA-1.0.1.8
// §4.2, AD-17 (c)).
static const uint8_t g_cargo_chance[PERSONALITIES] = {90, 90, 8,  60, 20,  5,
                                                      20, 20, 20, 5,  111, 112};
_Static_assert(sizeof g_cargo_chance / sizeof g_cargo_chance[0] == PERSONALITIES, "1584");
SPACE_STRING(str_op_crg_enemy, 7, "op.crg"); /* 158E */
SPACE_STRING(str_mode_w_cargo, 2, "w");      /* 1595 */

// A band of a d100 table: a roll below `below` (and not below the band before) gives value.
typedef struct EnemyBand {
    int16_t below, value;
} EnemyBand;

// The last band's bound, above every roll.
enum { BAND_END = 0x7FFF, BANDS_MAX = 8 };

// The personality tables (OVL04:065F's nested tests as port data: the same result for every roll
// 0-99; CP_223 D-1, R-1), in g_planets order, deep space ninth. KARPRI tests 21 twice, so its 5
// never comes (GD-1.0.1 RL-1, the kept quirk). A row of seven bands repeats its last.
enum { PLANETS = 8, DEEP_SPACE = 8 };
static const EnemyBand g_personality_bands[PLANETS + 1][BANDS_MAX] = {
    {{6, 11}, {16, 6}, {21, 5}, {31, 3}, {51, 4}, {61, 2}, {BAND_END, 1}, {BAND_END, 1}},  // ANADIA
    {{6, 11}, {16, 6}, {21, 5}, {31, 3}, {51, 4}, {66, 2}, {BAND_END, 1}, {BAND_END, 1}},  // COLIAR
    {{6, 11}, {16, 6}, {21, 5}, {36, 3}, {56, 4}, {76, 2}, {91, 10}, {BAND_END, 1}},       // TORIL
    {{11, 11}, {21, 6}, {21, 5}, {26, 3}, {31, 4}, {71, 2}, {BAND_END, 1}, {BAND_END, 1}}, // KARPRI
    {{6, 11}, {16, 6}, {21, 5}, {31, 3}, {46, 4}, {61, 2}, {BAND_END, 1}, {BAND_END, 1}}, // CHANDOS
    {{6, 11}, {21, 6}, {26, 5}, {56, 3}, {66, 4}, {76, 2}, {86, 10}, {BAND_END, 1}},      // GLYTH
    {{6, 11}, {26, 6}, {31, 5}, {46, 3}, {81, 4}, {91, 2}, {BAND_END, 1}, {BAND_END, 1}}, // GARDEN
    {{6, 11}, {16, 6}, {21, 5}, {31, 3}, {41, 4}, {56, 2}, {BAND_END, 1}, {BAND_END, 1}}, // H'CATHA
    {{6, 11}, {16, 6}, {21, 5}, {46, 3}, {76, 4}, {86, 2}, {BAND_END, 1}, {BAND_END, 1}}, // deep
};
_Static_assert(sizeof g_personality_bands / sizeof g_personality_bands[0] == PLANETS + 1, "065F");

// Personality 5's undead kinds by a d100 (OVL04:0B38's case 5): ghouls 19 to vampires 26.
static const EnemyBand g_undead_bands[BANDS_MAX] = {{3, 19},  {6, 20},  {16, 21}, {21, 22},
                                                    {31, 23}, {51, 24}, {71, 25}, {BAND_END, 26}};

// The cargo cases (the jump table at OVL04:0647), by personality: the records' count span (0: one
// record, no draw), the percent's base and span, the first and last cargo.crg records. 6's is the
// original's, unreachable: personality 6 has no cargo.
typedef struct EnemyCargoCase {
    int16_t count_span, percent_base, percent_span, first, last;
} EnemyCargoCase;
static const EnemyCargoCase g_cargo_cases[PERSONALITIES] = {
    {4, 75, 24, 126, 150}, {4, 75, 24, 126, 150}, {0, 1, 20, 156, 175},  {5, 10, 90, 126, 144},
    {3, 1, 20, 126, 139},  {0, 1, 20, 156, 175},  {4, 1, 100, 134, 146}, {4, 1, 100, 134, 146},
    {4, 50, 50, 1, 54},    {4, 1, 100, 134, 146}, {0, 1, 20, 156, 175},  {0, 1, 20, 156, 175}};
_Static_assert(sizeof g_cargo_cases / sizeof g_cargo_cases[0] == PERSONALITIES, "0647");

// enemy_personality_roll: the overrides' personalities, the mission's flag bits (ghost ship 80h,
// neogi 20h, slaver 40h) and the re-roll's bounds 16 and 56.
enum {
    PERSONALITY_3 = 3,
    PERSONALITY_4 = 4,
    PERSONALITY_5 = 5,
    PERSONALITY_6 = 6,
    PERSONALITY_7 = 7,
    PERSONALITY_9 = 9,
    MISSION_GHOST = 0x80,
    MISSION_NEOGI = 0x20,
    MISSION_SLAVER = 0x40,
    REROLL_7_BELOW = 16,
    REROLL_6_BELOW = 56
};

// The story stages the two rolls test.
enum { STAGE_1 = 1, STAGE_3 = 3, STAGE_5 = 5, STAGE_6 = 6, STAGE_7 = 7, STAGE_9 = 9 };

// enemy_ship_roll: the 8 random types (the draw's 8 never comes), the types and crew kinds it
// names, the mission's "no ship type" FFh, the neogi type's 30 % and the mission's 25 %, the war
// galley's 30 % and the dragonfly's 20 %, story 7's counts 5 and 6.
enum {
    SHIP_TYPES = 8,
    TYPE_NONE = 0xFF,
    TYPE_GALLEON = 0,
    TYPE_NAUTILOID = 1,
    TYPE_MAN_O_WAR = 2,
    TYPE_MIND_SPIDER = 3,
    TYPE_TRADESMAN = 4,
    TYPE_HAMMERSHIP = 5,
    TYPE_DEATHSPIDER = 6,
    TYPE_SQUID = 7,
    TYPE_WAR_GALLEY = 8,
    TYPE_DRAGONFLY = 9,
    TYPE_HIVEMOTHER = 10,
    KIND_HUMANS = 0,
    KIND_ELVES = 3,
    KIND_LIZARD_MEN = 6,
    KIND_ILLITHIDS = 12,
    KIND_NEOGI = 15,
    KINDS_HUMAN_RACES = 5,
    KINDS_RANDOM_3 = 12,
    KINDS_RANDOM_4 = 11,
    NEOGI_DEATHSPIDER_BELOW = 30,
    MISSION_DEATHSPIDER_BELOW = 25,
    WAR_GALLEY_BELOW = 30,
    DRAGONFLY_BELOW = 20,
    STORY7_MIND_SPIDER_BELOW = 5,
    STORY7_HIVEMOTHER = 6,
    ENEMY_TYPE_STORY9 = 2
};

// enemy_helm_roll: the small hull below 50, the helms and the bands 71, 80, 81, the illithids' 90
// % and the neogi's 70 %; personalities 6 and 7 have none.
enum {
    SMALL_HULL_BELOW = 50,
    HELM_NONE = 0,
    HELM_MINOR = 3,
    HELM_MAJOR = 4,
    HELM_SERIES = 6,
    HELM_LIFE_JAMMER = 7,
    HELM_FURNACE = 10,
    HELM_FURNACE_FROM = 71,
    HELM_LIFE_JAMMER_AT = 80,
    HELM_MINOR_FROM = 81,
    HELM_SERIES_BELOW = 90,
    HELM_NEOGI_BELOW = 70
};

// enemy_ship_options_roll: the option bits, the maneuver's cap 5, the material's 5, the thicker
// hull's 20 %, the chains' percentages, personality 5's six and the damaged ship's 11.
enum {
    OPT_RIGGING = 0x01,
    OPT_PLATING = 0x02,
    OPT_THICKER = 0x04,
    OPT_NETTING = 0x08,
    OPT_STRIPPED = 0x10,
    OPT_REBUILT = 0x20,
    MANEUVER_MAX = 5,
    MATERIAL_MAX = 5,
    THICKER_PERCENT = 20,
    STRIPPED_GUNNERY = 2,
    CHAIN_20 = 20,
    CHAIN_15 = 15,
    CHAIN_5 = 5,
    CHAIN_30 = 30,
    OPTIONS_ONE_OF = 6,
    PERSONALITIES_DAMAGED = 11
};

// The cargo: the market columns 6, the units 1-10, the 16 picks, the ton of 4000 pounds, the
// price bounds 50,000 and 200,000, the 12-bit fixed point; gold 2000 and its steps' 10; the error
// exits 94h and E3h.
enum {
    MARKETS = 6,
    UNITS_MAX = 10,
    UNITS_MIN = 1,
    PICK_RETRIES = 15,
    POUNDS_PER_TON = 4000,
    FIXED_SHIFT = 12,
    GOLD_BASE = 2000,
    GOLD_STEP = 10,
    ERROR_CARGO_OPEN = 0x94,
    ERROR_EMPTY_OPEN = 0xE3,
    COUNT_WORD = 2
};
static const int32_t PRICE_LOW = 50000;
static const int32_t PRICE_HIGH = 200000;

// rng's next draw scaled to 0..span - 1 (r x span / 8000h, as the original's LDIV of a positive
// product). A macro, so that a trace build records the draw under the ported function's name (as
// sf3_crew.c's CREW_DRAW).
#define ENEMY_DRAW(rng, span) ((int16_t)((int32_t)brand_rand(rng) * (span) / RAND_RANGE))

// The neogi's type: a deathspider at 30 %, else a mind spider (one draw).
#define ENEMY_NEOGI_TYPE(rng)                                                                      \
    ((int16_t)(ENEMY_DRAW(rng, PERCENT) < NEOGI_DEATHSPIDER_BELOW ? TYPE_DEATHSPIDER               \
                                                                  : TYPE_MIND_SPIDER))

// A type by the roll d: a hammership below b5, a squid ship below b7, else a war galley at 30 %
// or a galleon (one draw only then).
#define ENEMY_TYPE_5780(rng, d, b5, b7)                                                            \
    ((int16_t)((d) < (b5)                                    ? TYPE_HAMMERSHIP                     \
               : (d) < (b7)                                  ? TYPE_SQUID                          \
               : ENEMY_DRAW(rng, PERCENT) < WAR_GALLEY_BELOW ? TYPE_WAR_GALLEY                     \
                                                             : TYPE_GALLEON))

// The 8-, 16- and 32-bit wraps the original's registers make, without an implementation-defined
// conversion (CODE_GUIDELINE; as sf3_crew.c's).
static int8_t enemy_s8(uint8_t v) { return v < 0x80u ? (int8_t)v : (int8_t)((int16_t)v - 0x100); }

static int16_t enemy_s16(int32_t v)
{
    uint16_t u = (uint16_t)((uint32_t)v & 0xFFFFu);
    return u < 0x8000u ? (int16_t)u : (int16_t)((int32_t)u - 0x10000);
}

static int32_t enemy_s32(uint32_t u) { return u < 0x80000000u ? (int32_t)u : -(int32_t)~u - 1; }

static int32_t enemy_add32(int32_t a, int32_t b) { return enemy_s32((uint32_t)a + (uint32_t)b); }

// The low byte of a value, as a register's AL.
static uint8_t enemy_lo(int32_t v) { return (uint8_t)((uint32_t)v & 0xFFu); }

// The value of the first band whose bound is above roll (every table ends at BAND_END).
static int16_t enemy_band(const EnemyBand *bands, int16_t roll)
{
    int i = 0;
    while (roll >= bands[i].below) {
        i++;
    }
    return bands[i].value;
}

// The enemy's AI personality (CP_223 D-2, F-1; TA-1.0.1.8 AD-4, AD-17 (c)): the first planet of
// w's planet_count whose image s holds picks its table, none deep space's, by one d100; then an
// asteroid field 4; a mission encounter 5 (ghost ship), 3 (neogi or slaver) or 4; story stage 1
// with its trigger 4; a 6, 7 or 9 re-rolled by one d100 (below 16 7, below 56 6, else 9); story
// stage 3 with its arg 6. Writes nothing. F-1: a walk reaching index 8 still below planet_count,
// where the original read past the 8 images, is FATAL_PORT (the shipped count is 8).
// Original: SF3 enemy_personality_roll (OVL04:065F)
int16_t enemy_personality_roll(World *w, Sf3SceneState *s, BorlandRand *rng)
{
    SJ_TRACE_FN();
    int16_t i = 0;
    while (i < w->dgroup.planet_count) {
        if (i >= PLANETS) {
            proc_fatal(FATAL_PORT, 0, "enemy_personality_roll");
        }
        if (s->planet_images[i] != NULL) {
            break;
        }
        i++;
    }
    const EnemyBand *bands = g_personality_bands[i < PLANETS ? i : DEEP_SPACE];
    int16_t personality = enemy_band(bands, ENEMY_DRAW(rng, PERCENT));
    if (w->dgroup.in_asteroid_field != 0) {
        personality = PERSONALITY_4;
    }
    const SF3_GAME *game = &w->game;
    if (game->mission_encounter != 0) {
        if ((game->mission.flags & MISSION_GHOST) != 0) {
            personality = PERSONALITY_5;
        } else if ((game->mission.flags & (MISSION_NEOGI | MISSION_SLAVER)) != 0) {
            personality = PERSONALITY_3;
        } else {
            personality = PERSONALITY_4;
        }
    }
    if (w->dgroup.story_stage == STAGE_1 && w->dgroup.story_trigger != 0) {
        personality = PERSONALITY_4;
    }
    if (personality == PERSONALITY_6 || personality == PERSONALITY_9 ||
        personality == PERSONALITY_7) {
        int16_t d = ENEMY_DRAW(rng, PERCENT);
        personality = (int16_t)(d < REROLL_7_BELOW   ? PERSONALITY_7
                                : d < REROLL_6_BELOW ? PERSONALITY_6
                                                     : PERSONALITY_9);
    }
    if (w->dgroup.story_stage == STAGE_3 && w->dgroup.story_arg != 0) {
        personality = PERSONALITY_6;
    }
    return personality;
}

// The ship's type (returned) and crew kind (*kind) for a personality (CP_223 D-3, F-2, F-9;
// TA-1.0.1.8 AD-4, AD-17): a random type 0-7 first, then the original's loop over its switch, in
// its draw order (4's 0-5 and 7, 9's rolls going on as 5, 3 or 4), then the mission's and the
// story's overrides; only w's enemy_type is written. The quirks are kept (GD-1.0.1 RL-1, §13):
// personality 3's 0-10 reuse the first d100 for the type (always 5), and a neogi mission's
// enemy_type 4 is overwritten with 3 at once. GD:RL-4: no roll gives kind 13. F-2: a personality
// outside 0-11 goes straight to the overrides, as the original's unsigned test; without one that
// sets the kind the original stored a word it never wrote, so that is FATAL_PORT (TA-1.0.1.6 AD-8
// (c)'s treatment).
// Original: SF3 enemy_ship_roll (OVL04:0B38)
int16_t enemy_ship_roll(World *w, int16_t personality, int16_t *kind, BorlandRand *rng)
{
    SJ_TRACE_FN();
    int16_t type;
    do {
        type = ENEMY_DRAW(rng, SHIP_TYPES);
    } while (type == SHIP_TYPES);
    int16_t k = 0;
    // Every case of 0-11 sets the kind, 4's 0-5 and 7, 9's three through the case they go on to.
    bool kind_set = (uint16_t)personality < PERSONALITIES;
    bool again = kind_set;
    while (again) {
        again = false;
        switch (personality) {
        case 2:
        case 10:
            k = KIND_ELVES;
            type = TYPE_MAN_O_WAR;
            break;
        case 3: {
            int16_t d = ENEMY_DRAW(rng, PERCENT);
            if (d < 6) {
                k = ENEMY_DRAW(rng, KINDS_RANDOM_3);
                type = ENEMY_TYPE_5780(rng, d, 21, 56); // the reused roll: always 5
            } else if (d < 11) {
                k = KIND_LIZARD_MEN;
                type = ENEMY_TYPE_5780(rng, d, 26, 41); // the reused roll: always 5
            } else if (d < 26) {
                k = KIND_HUMANS;
                int16_t d2 = ENEMY_DRAW(rng, PERCENT);
                type = ENEMY_TYPE_5780(rng, d2, 26, 61);
            } else if (d < 56) {
                k = KIND_NEOGI;
                type = ENEMY_NEOGI_TYPE(rng);
            } else {
                type = TYPE_NAUTILOID;
                k = KIND_ILLITHIDS;
            }
            break;
        }
        case 4: {
            int16_t d = ENEMY_DRAW(rng, PERCENT);
            if (d > 60) {
                k = KIND_HUMANS;
                int16_t d2 = ENEMY_DRAW(rng, PERCENT);
                type = ENEMY_TYPE_5780(rng, d2, 26, 76);
            } else if (d > 40) {
                k = KIND_ILLITHIDS;
                type = TYPE_NAUTILOID;
            } else if (d > 25) {
                k = KIND_LIZARD_MEN;
                int16_t d2 = ENEMY_DRAW(rng, PERCENT);
                type = ENEMY_TYPE_5780(rng, d2, 21, 51);
            } else if (d > 15) {
                k = ENEMY_DRAW(rng, KINDS_RANDOM_4);
                int16_t d2 = ENEMY_DRAW(rng, PERCENT);
                type = ENEMY_TYPE_5780(rng, d2, 21, 51);
            } else if (d > 5) {
                k = KIND_NEOGI;
                type = ENEMY_NEOGI_TYPE(rng);
            } else {
                personality = PERSONALITY_5;
                again = true;
            }
            break;
        }
        case 5:
            k = enemy_band(g_undead_bands, ENEMY_DRAW(rng, PERCENT));
            break;
        case 6:
        case 8:
            k = KIND_HUMANS;
            break;
        case 7:
        case 9: {
            int16_t d = ENEMY_DRAW(rng, PERCENT);
            if (d > 50) {
                personality = PERSONALITY_4;
                again = true;
            } else if (d > 30) {
                personality = PERSONALITY_3;
                again = true;
            } else if (d > 10) {
                k = KIND_NEOGI;
                type = ENEMY_NEOGI_TYPE(rng);
            } else {
                personality = PERSONALITY_5;
                again = true;
            }
            break;
        }
        case 11: {
            int16_t d = ENEMY_DRAW(rng, PERCENT);
            k = ENEMY_DRAW(rng, KINDS_HUMAN_RACES);
            if (d < 91) {
                type = ENEMY_TYPE_5780(rng, d, 21, 41);
            } else {
                type = (int16_t)(ENEMY_DRAW(rng, PERCENT) < DRAGONFLY_BELOW ? TYPE_DRAGONFLY
                                                                            : TYPE_TRADESMAN);
            }
            break;
        }
        default: { // 0, 1
            int16_t d = ENEMY_DRAW(rng, PERCENT);
            k = ENEMY_DRAW(rng, KINDS_HUMAN_RACES);
            if (d < 51) {
                type = ENEMY_TYPE_5780(rng, d, 16, 26);
            } else {
                type = (int16_t)(ENEMY_DRAW(rng, PERCENT) < DRAGONFLY_BELOW ? TYPE_DRAGONFLY
                                                                            : TYPE_TRADESMAN);
            }
            break;
        }
        }
    }
    SF3_GAME *game = &w->game;
    const WorldDgroup *dg = &w->dgroup;
    if (game->mission_encounter != 0) {
        if ((game->mission.flags & MISSION_NEOGI) == 0) {
            if (game->mission.ship_type != TYPE_NONE) {
                type = game->mission.ship_type;
            }
        } else {
            if (game->mission.ship_type == TYPE_NONE) {
                type = (int16_t)(ENEMY_DRAW(rng, PERCENT) < MISSION_DEATHSPIDER_BELOW
                                     ? TYPE_DEATHSPIDER
                                     : TYPE_MIND_SPIDER);
            } else {
                game->enemy_type = PERSONALITY_4; // overwritten at once (the kept quirk)
                type = game->mission.ship_type;
            }
            game->enemy_type = PERSONALITY_3;
            k = KIND_NEOGI;
            kind_set = true;
        }
    }
    if (dg->story_stage == STAGE_1 && dg->story_trigger != 0) {
        game->enemy_type = PERSONALITY_4;
        type = TYPE_HAMMERSHIP;
        k = KIND_HUMANS;
        kind_set = true;
    }
    if (dg->story_stage == STAGE_5 && dg->story_count != 0) {
        game->enemy_type = PERSONALITY_3;
        type = TYPE_DEATHSPIDER;
        k = KIND_NEOGI;
        kind_set = true;
    }
    if (dg->story_stage == STAGE_6 && dg->story_arg != 0) {
        game->enemy_type = PERSONALITY_3;
        type = TYPE_DEATHSPIDER;
        k = KIND_NEOGI;
        kind_set = true;
    }
    if (dg->story_stage == STAGE_7 && dg->story_arg != 0) {
        game->enemy_type = PERSONALITY_3;
        k = KIND_NEOGI;
        kind_set = true;
        if (dg->story_count < STORY7_MIND_SPIDER_BELOW) {
            type = TYPE_MIND_SPIDER;
        } else if (dg->story_count == STORY7_HIVEMOTHER) {
            type = TYPE_HIVEMOTHER;
        } else {
            type = TYPE_DEATHSPIDER;
        }
    }
    if (dg->story_stage == STAGE_9) {
        game->enemy_type = ENEMY_TYPE_STORY9;
        type = TYPE_MAN_O_WAR;
        k = KIND_ELVES;
        kind_set = true;
    }
    if (!kind_set) {
        proc_fatal(FATAL_PORT, 0, "enemy_ship_roll");
    }
    *kind = k;
    return type;
}

// The ship's helm (CP_223 D-4; TA-1.0.1.8 AD-4): hull_max below 50 (signed) by a d100 a major
// helm (0-70), a furnace (71-79), a life jammer (80) or a minor helm (81-99), then illithids
// (kind 12) a series helm at 90 % or neogi (kind 15) a life jammer at 70 %, a second draw for those
// two kinds only; a bigger ship a major helm. Personalities 6 and 7 none (0).
// Original: SF3 enemy_helm_roll (OVL04:1362)
void enemy_helm_roll(SHIP *ship, int16_t kind, int16_t personality, BorlandRand *rng)
{
    SJ_TRACE_FN();
    if (ship->hull_max < SMALL_HULL_BELOW) {
        int16_t d = ENEMY_DRAW(rng, PERCENT);
        if (d >= HELM_MINOR_FROM) {
            ship->helm = HELM_MINOR;
        } else if (d == HELM_LIFE_JAMMER_AT) {
            ship->helm = HELM_LIFE_JAMMER;
        } else if (d >= HELM_FURNACE_FROM) {
            ship->helm = HELM_FURNACE;
        } else {
            ship->helm = HELM_MAJOR;
        }
        if (kind == KIND_ILLITHIDS) {
            if (ENEMY_DRAW(rng, PERCENT) < HELM_SERIES_BELOW) {
                ship->helm = HELM_SERIES;
            }
        } else if (kind == KIND_NEOGI && ENEMY_DRAW(rng, PERCENT) < HELM_NEOGI_BELOW) {
            ship->helm = HELM_LIFE_JAMMER;
        }
    } else {
        ship->helm = HELM_MAJOR;
    }
    if (personality == PERSONALITY_6 || personality == PERSONALITY_7) {
        ship->helm = HELM_NONE;
    }
}

// The options' effects (CP_223 D-5), port-only helpers that draw nothing: each sets its bit.
// Extra rigging: maneuver - 1 when nonzero, crew_min + crew_min / 2 as a byte (the original's six
// forms all give it), maneuver_base = maneuver.
static void enemy_rigging(SHIP *ship)
{
    ship->options |= OPT_RIGGING;
    if (ship->maneuver != 0) {
        ship->maneuver = enemy_lo(ship->maneuver - 1);
    }
    ship->crew_min = enemy_lo(ship->crew_min + ship->crew_min / 2);
    ship->maneuver_base = ship->maneuver;
}

// Stripped: maneuver - 1 when nonzero, gunnery + 2 as a byte.
static void enemy_stripped(SHIP *ship)
{
    ship->options |= OPT_STRIPPED;
    if (ship->maneuver != 0) {
        ship->maneuver = enemy_lo(ship->maneuver - 1);
    }
    ship->gunnery = enemy_lo(ship->gunnery + STRIPPED_GUNNERY);
}

static void enemy_netting(SHIP *ship) { ship->options |= OPT_NETTING; }

// Armour plating: gunnery - 1, maneuver + 1 as bytes, a maneuver above 5 (signed) 5.
static void enemy_plating(SHIP *ship)
{
    ship->options |= OPT_PLATING;
    ship->gunnery = enemy_lo(ship->gunnery - 1);
    ship->maneuver = enemy_lo(ship->maneuver + 1);
    if (enemy_s8(ship->maneuver) > MANEUVER_MAX) {
        ship->maneuver = MANEUVER_MAX;
    }
}

// Thicker hull: gunnery - 1, cargo_capacity less its 16-bit product by 20, / 100 (truncating).
static void enemy_thicker(SHIP *ship)
{
    ship->options |= OPT_THICKER;
    ship->gunnery = enemy_lo(ship->gunnery - 1);
    int16_t cut = (int16_t)(enemy_s16((int32_t)ship->cargo_capacity * THICKER_PERCENT) / PERCENT);
    ship->cargo_capacity = enemy_s16(ship->cargo_capacity - cut);
}

// Rebuilt (bit 5): hull_material + 1 while below 5 (unsigned).
static void enemy_rebuilt(SHIP *ship)
{
    ship->options |= OPT_REBUILT;
    if (ship->hull_material < MATERIAL_MAX) {
        ship->hull_material++;
    }
}

// The ship's options (CP_223 D-5; TA-1.0.1.8 AD-4): the original's loop over its switch while the
// personality is below 12 (unsigned), each chain stopping at its first failed roll (a d100 at or
// above the percentage): 0, 1 20 % rigging, stripped, netting, rebuilt; 2, 10 nothing for kind 3,
// else 5 % thicker, rigging, netting, plating; 3 15 % rigging, netting; 4 20 % netting, rigging,
// plating, rebuilt; 5 20 %, then one of six by a draw of 6; 11 30 % thicker, rigging, netting,
// then 5 % rebuilt; 8 nothing; 6, 7 and 9 the hull (d100 x hull_max as a 16-bit product, / 100, 0
// taken as 1), then a personality drawn 0-10 and the loop again. Personalities 2 and 10 never get
// options, their crews being kind 3 (GD-1.0.1 RL-1, the kept quirk).
// Original: SF3 enemy_ship_options_roll (OVL04:1464)
void enemy_ship_options_roll(SHIP *ship, int16_t personality, int16_t kind, BorlandRand *rng)
{
    SJ_TRACE_FN();
    while ((uint16_t)personality < PERSONALITIES) {
        switch (personality) {
        case 0:
        case 1:
            if (ENEMY_DRAW(rng, PERCENT) >= CHAIN_20) {
                return;
            }
            enemy_rigging(ship);
            if (ENEMY_DRAW(rng, PERCENT) >= CHAIN_20) {
                return;
            }
            enemy_stripped(ship);
            if (ENEMY_DRAW(rng, PERCENT) >= CHAIN_20) {
                return;
            }
            enemy_netting(ship);
            if (ENEMY_DRAW(rng, PERCENT) >= CHAIN_20) {
                return;
            }
            enemy_rebuilt(ship);
            return;
        case 2:
        case 10:
            if (kind == KIND_ELVES) {
                return;
            }
            if (ENEMY_DRAW(rng, PERCENT) >= CHAIN_5) {
                return;
            }
            enemy_thicker(ship);
            if (ENEMY_DRAW(rng, PERCENT) >= CHAIN_5) {
                return;
            }
            enemy_rigging(ship);
            if (ENEMY_DRAW(rng, PERCENT) >= CHAIN_5) {
                return;
            }
            enemy_netting(ship);
            if (ENEMY_DRAW(rng, PERCENT) >= CHAIN_5) {
                return;
            }
            enemy_plating(ship);
            return;
        case 3:
            if (ENEMY_DRAW(rng, PERCENT) >= CHAIN_15) {
                return;
            }
            enemy_rigging(ship);
            if (ENEMY_DRAW(rng, PERCENT) >= CHAIN_15) {
                return;
            }
            enemy_netting(ship);
            return;
        case 4:
            if (ENEMY_DRAW(rng, PERCENT) >= CHAIN_20) {
                return;
            }
            enemy_netting(ship);
            if (ENEMY_DRAW(rng, PERCENT) >= CHAIN_20) {
                return;
            }
            enemy_rigging(ship);
            if (ENEMY_DRAW(rng, PERCENT) >= CHAIN_20) {
                return;
            }
            enemy_plating(ship);
            if (ENEMY_DRAW(rng, PERCENT) >= CHAIN_20) {
                return;
            }
            enemy_rebuilt(ship);
            return;
        case 5:
            if (ENEMY_DRAW(rng, PERCENT) >= CHAIN_20) {
                return;
            }
            switch (ENEMY_DRAW(rng, OPTIONS_ONE_OF)) {
            case 0:
                enemy_rigging(ship);
                break;
            case 1:
                enemy_plating(ship);
                break;
            case 2:
                enemy_thicker(ship);
                break;
            case 3:
                enemy_netting(ship);
                break;
            case 4:
                enemy_stripped(ship);
                break;
            default: // 5
                enemy_rebuilt(ship);
                break;
            }
            return;
        case 8:
            return;
        case 11:
            if (ENEMY_DRAW(rng, PERCENT) >= CHAIN_30) {
                return;
            }
            enemy_thicker(ship);
            if (ENEMY_DRAW(rng, PERCENT) >= CHAIN_30) {
                return;
            }
            enemy_rigging(ship);
            if (ENEMY_DRAW(rng, PERCENT) >= CHAIN_30) {
                return;
            }
            enemy_netting(ship);
            if (ENEMY_DRAW(rng, PERCENT) >= CHAIN_5) {
                return;
            }
            enemy_rebuilt(ship);
            return;
        default: { // 6, 7, 9
            int16_t d = ENEMY_DRAW(rng, PERCENT);
            ship->hull = (int16_t)(enemy_s16((int32_t)d * ship->hull_max) / PERCENT);
            if (ship->hull == 0) {
                ship->hull = 1;
            }
            personality = ENEMY_DRAW(rng, PERSONALITIES_DAMAGED);
            break;
        }
        }
    }
}

// (price << 12) / 50000 >> 12: LXLSH@ (32-bit wrap), LDIV@ (truncating), LXRSH@ (arithmetic).
static int32_t enemy_price_tons(int32_t price)
{
    int32_t q = enemy_s32((uint32_t)price << FIXED_SHIFT) / PRICE_LOW;
    return q >= 0 ? q >> FIXED_SHIFT : ~(~q >> FIXED_SHIFT);
}

// Adds count records to the open OP.CRG (CP_223 D-6, F-4 to F-8; TA-1.0.1.8 AD-4, AD-17 (b), (c);
// TA-1.0.1.6 AD-8 (f)): units = percent x w's enemy cargo_capacity (a 16-bit product) / 100 /
// count, at most 10, at least 1; the count word + count (16 bits) written back, then per record a
// pick in first..last (no draw for a range of 1 or less) read by cargo_read into one record never
// cleared between reads, again (16 reads at most) while its port_percent at w's enemy_market is
// negative; its amount: price up to 50,000 (or negative) units x 4000, but the fixed-point price /
// 50000 x 4000 when price x units (32-bit) is above 50,000 (1 pound for cheap goods in bulk: the
// kept quirk); up to 200,000 the fixed-point price / 50000 x 4000; above price / 50000 x 4000; all
// x 4000 in 16 bits, 0 taken as 1; the 93 bytes appended. F-4: a count of 0 is FATAL_PORT before
// the division; F-5: a market above 5, read past port_percent, FATAL_PORT before that read; F-6:
// the count word is read into a word set to 0 (an OP.CRG shorter than 2 bytes reads 0).
// Original: SF3 enemy_cargo_add (OVL04:0000)
void enemy_cargo_add(World *w, int16_t percent, int16_t count, int16_t first, int16_t last,
                     FILEOBJ *file, BorlandRand *rng)
{
    SJ_TRACE_FN();
    int16_t units = (int16_t)(enemy_s16((int32_t)percent * w->game.enemy.cargo_capacity) / PERCENT);
    if (count == 0) {
        proc_fatal(FATAL_PORT, 0, "enemy_cargo_add");
    }
    units = (int16_t)(units / count);
    if (units > UNITS_MAX) {
        units = UNITS_MAX;
    }
    if (units < UNITS_MIN) {
        units = UNITS_MIN;
    }
    uint8_t word[COUNT_WORD] = {0, 0};
    file_seek(file, 0, 0);
    file_read(file, word, COUNT_WORD);
    uint16_t total = (uint16_t)(word[0] | (word[1] << 8));
    total = (uint16_t)(total + (uint16_t)count);
    word[0] = (uint8_t)(total & 0xFFu);
    word[1] = (uint8_t)(total >> 8);
    file_seek(file, 0, 0);
    file_write(file, word, COUNT_WORD);
    file_seek(file, 0, 2);
    uint8_t market = w->enemy_crew.enemy_market;
    CARGO rec = {0};
    for (int16_t i = 0; i < count; i++) {
        int16_t range = enemy_s16(last - first + 1);
        int16_t tries = 0;
        bool again;
        do {
            int16_t index = first;
            if (range > 1) {
                index = enemy_s16(first + ENEMY_DRAW(rng, range));
            }
            cargo_read(index, &rec);
            if (market >= MARKETS) {
                proc_fatal(FATAL_PORT, 0, "enemy_cargo_add");
            }
            again = rec.port_percent[market] < 0 && tries < PICK_RETRIES;
            tries++;
        } while (again);
        int32_t price = rec.price;
        uint32_t tons;
        if (price <= PRICE_LOW) {
            tons = (uint32_t)units;
            if (enemy_s32((uint32_t)price * (uint32_t)units) > PRICE_LOW) {
                tons = (uint32_t)enemy_price_tons(price);
            }
        } else if (price <= PRICE_HIGH) {
            tons = (uint32_t)enemy_price_tons(price);
        } else {
            tons = (uint32_t)(price / PRICE_LOW);
        }
        rec.amount = (uint16_t)((tons * POUNDS_PER_TON) & 0xFFFFu);
        if (rec.amount == 0) {
            rec.amount = 1;
        }
        uint8_t buf[CARGO_SIZE];
        world_cargo_write(&rec, buf);
        file_write(file, buf, CARGO_SIZE);
    }
}

// The enemy's cargo and gold (CP_223 D-7, F-3, F-9; TA-1.0.1.8 AD-4, AD-17 (c); TA-1.0.1 §4.3 rule
// 2: OP.CRG is the current game's): OP.CRG removed; unless personality 6, a d100 below
// g_cargo_chance (10 and 11 always: GD-1.0.1 RL-5) gives w's enemy_market a draw of 6, a new
// OP.CRG (error_exit(94h) when it cannot be made) with the word 0 and the personality's case (its
// count drawn before its percent) through enemy_cargo_add; otherwise enemy_market 0 and an OP.CRG
// of the word 0 alone (error_exit(E3h)). Then w's enemy_gold = 2000 + for i < treasure_level, j <=
// i, d100 (dice_roll) + 10 x a draw of 100 + 10, in 32 bits. F-3: a personality outside 0-11,
// whose chance the original read past its table, is FATAL_PORT before the read (6 returns first).
// Original: SF3 enemy_cargo_generate (OVL04:022F)
void enemy_cargo_generate(World *w, int16_t treasure_level, int16_t personality, BorlandRand *rng)
{
    SJ_TRACE_FN();
    (void)files_unlink(str_op_crg_enemy);
    bool cargo = false;
    if (personality != PERSONALITY_6) {
        if ((uint16_t)personality >= PERSONALITIES) {
            proc_fatal(FATAL_PORT, 0, "enemy_cargo_generate");
        }
        cargo = ENEMY_DRAW(rng, PERCENT) < (int16_t)g_cargo_chance[personality];
    }
    uint8_t zero[COUNT_WORD] = {0, 0};
    if (cargo) {
        w->enemy_crew.enemy_market = enemy_lo(ENEMY_DRAW(rng, MARKETS));
        FILEOBJ *f = file_open(str_op_crg_enemy, str_mode_w_cargo);
        if (f == NULL) {
            error_exit(ERROR_CARGO_OPEN);
        }
        file_write(f, zero, COUNT_WORD);
        const EnemyCargoCase *c = &g_cargo_cases[personality];
        int16_t count = 1;
        if (c->count_span != 0) {
            count = (int16_t)(ENEMY_DRAW(rng, c->count_span) + 1);
        }
        int16_t pct = (int16_t)(ENEMY_DRAW(rng, c->percent_span) + c->percent_base);
        enemy_cargo_add(w, pct, count, c->first, c->last, f, rng);
        file_close(f);
    } else {
        w->enemy_crew.enemy_market = 0;
        FILEOBJ *f = file_open(str_op_crg_enemy, str_mode_w_cargo);
        if (f == NULL) {
            error_exit(ERROR_EMPTY_OPEN);
        }
        file_write(f, zero, COUNT_WORD);
        file_close(f);
    }
    static const DICE d100 = {PERCENT, 1, 0};
    int32_t gold = GOLD_BASE;
    for (int16_t i = 0; i < treasure_level; i++) {
        for (int16_t j = 0; j <= i; j++) {
            int16_t d = dice_roll(rng, &d100);
            int16_t r = ENEMY_DRAW(rng, PERCENT);
            gold = enemy_add32(gold, (int32_t)r * GOLD_STEP + d + GOLD_STEP);
        }
    }
    w->enemy_crew.enemy_gold = gold;
}
