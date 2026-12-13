// [DR-1.0.1 #225] game/space: an encounter's start (TA-1.0.1.8 §4.1, §4.2, §4.3, AD-1, AD-4, AD-9,
// AD-17; GD-1.0.1 RL-1, RL-4, RL-5, PD-52, PD-68, AC-32; IP-1.0.1.8 T-2.3; coding plan CP_225 D-1
// to D-5, D-7): citadel_ship_load, encounter_generate, combat_crew_hp_load (a rule function on a
// caller's World and party: TA-1.0.1.8 §4.4) and encounter_start, with g_hostility_table,
// g_bearing_names, g_ship_class_names and the strings only these read (TA-1.0.1.8 §4.2). SJ_decomp
// src/sf3/OVL02.c, src/sf3/CODE_2BDC.c (g_ship_class_names) and SF3's disassembly (linear
// 4E755-4F90A); docs/game/sf3-encounters.md "Encounters" and its Quirks.
// [DR-1.0.1 #247] captain_add_item (IP-1.0.1.8 T-6.1; CP_247 D-3): OVL02.c, SF3's disassembly
// 4E690-4E754.
#include "game/space/space.h"
#include "space_internal.h"

#include "audio/audio.h"
#include "engine/draw/draw.h"
#include "engine/files/files.h"
#include "engine/gui/gui.h"
#include "engine/mem/mem.h"
#include "engine/proc/proc.h"
#include "engine/text/text.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"
#include "game/world/world.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// Every copy below is bounded by its buffer; the analyzer asks for Annex K's _s functions, which
// are not portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// The draws' range 8000h and the percentages' 100.
enum { RAND_RANGE = 0x8000, PERCENT = 100 };

// The hostility table's rows: our ship's picture by 29 crew kinds, 348 bytes (12E6; CP_225 F-2).
enum { HOSTILITY_KINDS = 29, HOSTILITY_SIZE = 348 };

// 12E6: the hostility by our ship's picture (row) and the enemy's crew kind (column), OVL02.c's
// bytes; read only here (the decompile's other "g_hostility_table + n" uses are other fields:
// space_internal.h). Row 11 is all zero, as OVL02.c's initializer and SF3.bin's bytes leave it.
static const int8_t g_hostility_table[HOSTILITY_SIZE] = {
    -45, -35, -35, -30, -30, -20, -10, 30,  30,  30,  30,  30, 10,  20,  55,  65,  60,  60,  60,
    60,  60,  60,  60,  60,  60,  60,  60,  60,  60,  20,  20, 20,  20,  20,  20,  20,  0,   0,
    0,   0,   0,   -45, 10,  20,  55,  60,  60,  60,  60,  60, 60,  60,  60,  60,  60,  60,  60,
    60,  -50, -35, -35, -35, -30, -30, -30, 60,  60,  60,  60, 60,  -10, 10,  35,  55,  60,  60,
    60,  60,  60,  60,  60,  60,  60,  60,  60,  60,  60,  65, 65,  65,  90,  65,  65,  65,  65,
    65,  65,  65,  60,  0,   30,  -30, -30, 60,  60,  60,  60, 60,  60,  60,  60,  60,  60,  60,
    60,  60,  -45, -35, -35, -30, -30, -20, -10, 55,  55,  55, 55,  50,  30,  20,  35,  75,  80,
    60,  60,  60,  60,  60,  60,  60,  60,  60,  60,  60,  60, -25, -25, -25, -20, -20, -20, -10,
    35,  35,  35,  35,  30,  10,  20,  30,  45,  60,  60,  60, 60,  60,  60,  60,  60,  60,  60,
    60,  60,  60,  75,  75,  75,  70,  70,  70,  40,  45,  45, 45,  45,  30,  0,   20,  -50, -55,
    -60, 60,  60,  60,  60,  60,  60,  60,  60,  60,  60,  60, 60,  0,   0,   0,   0,   0,   0,
    0,   45,  45,  45,  45,  30,  0,   20,  45,  65,  70,  60, 60,  60,  60,  60,  60,  60,  60,
    60,  60,  60,  60,  -45, -35, -35, -30, -30, -20, -10, 30, 30,  30,  30,  30,  10,  20,  55,
    65,  60,  60,  60,  60,  60,  60,  60,  60,  60,  60,  60, 60,  60,  -45, -35, -35, -30, -30,
    -20, -10, 55,  55,  55,  55,  50,  30,  20,  35,  75,  80, 60,  60,  60,  60,  60,  60,  60,
    60,  60,  60,  60,  60,  85,  85,  85,  90,  90,  90,  90, 95,  95,  95,  95,  30,  0,   20,
    -50, -55, -60, 60,  60,  60,  60,  60,  60,  60,  60,  60, 60,  60,  60};
_Static_assert(sizeof g_hostility_table == HOSTILITY_SIZE, "12E6");

// OVL02's strings (144E-1557) with their sizes; [DR-1.0.1 #247] str_add_item_view_itm_mn (1442),
// T-6.1's, follows them.
SPACE_STRING(str_citadel, 8, "citadel");                               /* 144E */
SPACE_STRING(str_bearing_names_bow, 4, "BOW");                         /* 1456 */
SPACE_STRING(str_starboard_bow, 14, "STARBOARD BOW");                  /* 145A */
SPACE_STRING(str_starboard, 10, "STARBOARD");                          /* 1468 */
SPACE_STRING(str_starboard_stern, 16, "STARBOARD STERN");              /* 1472 */
SPACE_STRING(str_port_stern, 11, "PORT STERN");                        /* 1482 */
SPACE_STRING(str_port, 5, "PORT");                                     /* 148D */
SPACE_STRING(str_port_bow, 9, "PORT BOW");                             /* 1492 */
SPACE_STRING(str_shp_msh_fmt, 9, "shp%ds%d");                          /* 149B */
SPACE_STRING(str_ship_off_fmt, 26, "CAPTAIN! SHIP OFF THE %s.");       /* 14A4 */
SPACE_STRING(str_ghost_ship, 31, "ITS AN EVIL UNDEAD GHOST SHIP!");    /* 14BE */
SPACE_STRING(str_its_a, 7, "ITS A ");                                  /* 14DD */
SPACE_STRING(str_kind_neogi, 7, " NEOGI");                             /* 14E4 */
SPACE_STRING(str_kind_slaver, 8, " SLAVER");                           /* 14EB */
SPACE_STRING(str_kind_pirate, 8, " PIRATE");                           /* 14F3 */
SPACE_STRING(str_dwarven_citadel, 24, "ITS A DWARVEN CITADEL!!");      /* 14FB */
SPACE_STRING(str_crew_hp_default_crw, 12, "default.crw");              /* 1513 */
SPACE_STRING(str_crew_hp_mode_r, 2, "r");                              /* 151F */
SPACE_STRING(str_generating_encounter, 21, "GENERATING ENCOUNTER");    /* 1521 */
SPACE_STRING(str_log_citadel, 33, ": Encountered a DWARVEN CITADEL!"); /* 1536 */
SPACE_STRING(str_log_encountered_fmt, 20, ": Encountered a %s!");      /* 1557 */
// [DR-1.0.1 #247] captain_add_item's block (CP_247 D-3).
SPACE_STRING(str_add_item_view_itm_mn, 12, "view itm mn"); /* 1442 */

// [DR-1.0.1 #247] captain_add_item: the captain's 16 items and the block's error_exit(31h).
enum { CAPTAIN_ITEMS = 16, ERROR_ADD_ITEM_BLOCK = 0x31 };

// The ghost line's tail "!" (14DB = 14BE + 1Dh), which the kind's line ends with (CP_225 F-9).
enum { GHOST_TAIL_AT = 0x1D };
// The fifth bearing "STERN" is "STARBOARD STERN" + 10 (12C6's [4]).
enum { STERN_AT = 10 };

// 12C6: the bearings of the lookout's line, eighths of the circle from the bow to starboard.
enum { BEARINGS = 8 };
static const char *const g_bearing_names[BEARINGS] = {
    str_bearing_names_bow,          str_starboard_bow, str_starboard, str_starboard_stern,
    str_starboard_stern + STERN_AT, str_port_stern,    str_port,      str_port_bow};
_Static_assert(sizeof g_bearing_names / sizeof g_bearing_names[0] == BEARINGS, "12C6");

// [DR-1.0.1 #238] 00F5 and its 12 strings (0193-0209), the log's class names by the enemy's
// picture, are space_internal.h's: sf3_shipmenu.c's TYPE row reads them too (TA-1.0.1.8 §4.2;
// CP_238 D-5).

// The citadel (CP_225 F-12): hull 2000, the ten weapons, the record citadel_ship_load writes on
// g_game->enemy (picture 'b', tonnage 200, speed 0, crew 70-80, type 63h), the object's kind 6,
// story stage 3 with its argument, crew kind 28 and personality 8; error_exit(64h).
enum {
    CITADEL_HULL = 2000,
    SHIP_WEAPONS = 10,
    CITADEL_PICTURE = 'b',
    CITADEL_TONNAGE = 200,
    CITADEL_CREW_MIN = 70,
    CITADEL_CREW_MAX = 80,
    CITADEL_TYPE = 0x63,
    CITADEL_OBJ_KIND = 6,
    STORY_CITADEL = 3,
    CITADEL_KIND = 28,
    CITADEL_PERSONALITY = 8,
    ERROR_CITADEL = 0x64
};

// The enemy's nine views (shp<picture>s<view>) and their error_exit(B6h).
enum { ENEMY_VIEWS = 9, ERROR_SHP = 0xB6 };

// The air (CP_225 F-4): tonnage x 64 over the crew's half-sum; personality 6's 40 % none,
// quality 3.
enum { AIR_SHIFT_MUL = 64, PERSONALITY_GHOST = 6, AIR_NONE_BELOW = 40, AIR_QUALITY_NONE = 3 };

// The size (CP_225 F-5): 1500 at 40 tons, 33 a ton, at least 1100 and at most 3500.
enum {
    SIZE_BASE = 0x5DC,
    SIZE_TONS = 40,
    SIZE_PER_TON = 33,
    ENEMY_SIZE_MIN = 0x44C,
    ENEMY_SIZE_MAX = 0xDAC
};

// The speed and maneuver (CP_225 F-5): the penalty's 1000h carrying the level, speed at least 3,
// maneuver at most 5.
enum { SPEED_LEVEL = 0x1000, SPEED_MIN = 3, MANEUVER_MAX = 5 };

// The hostility (CP_225 F-5): personalities 0 and 1 draw 75, the others 85 + 15; a crew kind above
// 11 adds morale / 3; the tactic below 31 is 3, below 67 2, else 0.
enum {
    HOSTILITY_CALM_SPAN = 75,
    HOSTILITY_SPAN = 85,
    HOSTILITY_BASE = 15,
    KIND_MORALE_ABOVE = 11,
    MORALE_DIV = 3,
    TACTIC_EVADE_BELOW = 31,
    TACTIC_WARY_BELOW = 67
};

// The tactics and personalities the switch names, the sceptre's ship types, the forced tactic and
// hostility, the stages.
enum {
    TACTIC_ATTACK = 0,
    TACTIC_1 = 1,
    TACTIC_2 = 2,
    TACTIC_3 = 3,
    TACTIC_FLEE = 4,
    TACTIC_5 = 5,
    TACTIC_6 = 6,
    PERSONALITY_MAX = 11,
    SCEPTRE_SHIP_A = 4,
    SCEPTRE_SHIP_B = 7,
    FORCED_HOSTILITY = 20,
    STORY_TRUCE = 9,
    STORY_FIRST = 1,
    STORY_FIRST_HOSTILITY = 5
};

// The switch's thresholds (CP_225 F-5; the docs' table).
enum {
    MORALE_SOLDIER_BELOW = -30,
    MORALE_MERCHANT_BELOW = -5,
    MORALE_HIGH_ABOVE = 20,
    MERCHANT_RUN_BELOW = 90,
    HALF_CHANCE = 50,
    TRADER_FLEE_AT_MOST = 20,
    TRADER_TACTIC_AT_MOST = 35
};

// The placement (CP_225 F-8): 2000 + a draw of 2000 on each axis, the fixed-point shift 12, the
// quadrant offsets 200h and 400h, the heading's mask; the enemy's helm-0 speed 1 + a draw of 3.
enum {
    PLACE_MIN = 2000,
    PLACE_SPAN = 2000,
    ASIN_SHIFT = 12,
    QUARTER_TURN = 0x200,
    HALF_TURN = 0x400,
    HEADING_MASK = 0x3FF,
    DRIFT_SPAN = 3
};

// The lookout (CP_225 F-9): bridge position 5; the bearing rounded by 20h, eighths by >> 7; the
// mission flags; the lines' colours 4 and 0Fh; the line buffer's 180 bytes.
enum {
    POSITION_LOOKOUT = 5,
    BEARING_ROUND = 0x20,
    BEARING_SHIFT = 7,
    MISSION_GHOST = 0x80,
    MISSION_NEOGI = 0x20,
    MISSION_SLAVER = 0x40,
    COLOR_LOOKOUT = 4,
    COLOR_CITADEL = 0x0F,
    LOOKOUT_LINE = 180
};

// combat_crew_hp_load (CP_225 F-10): bridge position 2, the officers, the crew table's 120 words,
// the file's count word and 524-byte records (hp at +08h, conditions +84h, 14h bytes);
// error_exit(235h).
enum {
    POSITION_HELM = 2,
    OFFICERS = 10,
    CREW_HP_SLOTS = 120,
    COUNT_WORD = 2,
    CREW_RECORD = 0x20C,
    RECORD_HP_AT = 0x08,
    RECORD_CONDITIONS_AT = 0x84,
    RECORD_CONDITIONS = 0x14,
    ERROR_CRW = 0x235
};
_Static_assert(sizeof g_party.crew[0].conditions == RECORD_CONDITIONS, "CHR.md +84h");
_Static_assert(sizeof g_world.game.crew_hp / sizeof g_world.game.crew_hp[0] == CREW_HP_SLOTS,
               "+01F2");

// encounter_start (CP_225 F-11): the box's colours 20h and 0Fh, the combat state, the four hit
// counters, the weapons' -10, the distance 2000, the songs.
enum {
    COLOR_BOX = 0x20,
    COLOR_BOX_CLOSE = 0x0F,
    COMBAT_ACTIVE = 1,
    HIT_COUNTERS = 4,
    WEAPON_READY = -10,
    ENEMY_DIST = 2000,
    SONG_COMBAT = 2,
    SONG_TRUCE = 1,
    STORY_LOG_TRIGGER = 1
};

// The 8-, 16- and 32-bit wraps the original's registers make, without an implementation-defined
// conversion (CODE_GUIDELINE; as sf3_enemy_crew.c's).
static int8_t enc_s8(uint8_t v) { return v < 0x80u ? (int8_t)v : (int8_t)((int16_t)v - 0x100); }

static int16_t enc_s16(int32_t v)
{
    uint16_t u = (uint16_t)((uint32_t)v & 0xFFFFu);
    return u < 0x8000u ? (int16_t)u : (int16_t)((int32_t)u - 0x10000);
}

static int32_t enc_s32(uint32_t v)
{
    return v < 0x80000000u ? (int32_t)v : (int32_t)(v - 0x80000000u) + INT32_MIN;
}

static uint8_t enc_lo(int32_t v) { return (uint8_t)((uint32_t)v & 0xFFu); }

// SAR n of a non-negative word (the crew bytes zero-extended).
static int16_t enc_sar(int16_t v, int n) { return (int16_t)(v >> n); }

// encounter_generate's draw scaled to 0..span - 1 (r x span / 8000h, the original's LDIV,
// truncating), named encounter_generate in a trace build whichever port-only helper makes it.
#ifdef SJPORT_TRACE
#define ENC_RAND() brand_rand_traced(&g_rand, "encounter_generate")
#else
#define ENC_RAND() brand_rand(&g_rand)
#endif
#define ENC_DRAW(span) ((int16_t)((int32_t)ENC_RAND() * (span) / RAND_RANGE))

// Story stage 3 with its argument: the citadel's encounter.
static bool enc_citadel(void)
{
    return g_world.dgroup.story_stage == STORY_CITADEL && g_world.dgroup.story_arg != 0;
}

// The dwarven citadel in place of ship_load (CP_225 F-12): ship zeroed (the port's whole struct,
// weapons_items with it), hull and hull_max 2000; with weapons their ten ids 0 and weapons_items
// weapons (TA-1.0.1.4 AD-3; the record's far pointer stays 0, which nothing reads: TA-1.0.1.5
// AD-9); image [0] freed when loaded, then CITADEL (NULL: error_exit(64h), behind C2's FATAL_FILE);
// enemy_ship_type 0, the enemy object's kind 6, and g_world's enemy record (not ship: the kept
// quirk, GD-1.0.1 RL-1) picture 'b', tonnage 200, speed 0, crew 70-80, type 63h.
// Original: SF3 citadel_ship_load (OVL02:00C5)
void citadel_ship_load(SHIP *ship, ITEM *weapons)
{
    SJ_TRACE_FN();
    static const SHIP zero_ship = {0};
    *ship = zero_ship;
    ship->hull_max = CITADEL_HULL;
    ship->hull = CITADEL_HULL;
    if (weapons != NULL) {
        for (int i = 0; i < SHIP_WEAPONS; i++) {
            weapons[i].id = 0;
        }
    }
    ship->weapons_items = weapons;
    if (g_sf3.enemy_ship_images[0] != NULL) {
        mem_free_wrapper(g_sf3.enemy_ship_images[0], NULL);
    }
    g_sf3.enemy_ship_images[0] = msh_load(str_citadel);
    if (g_sf3.enemy_ship_images[0] == NULL) {
        error_exit(ERROR_CITADEL);
    }
    g_world.dgroup.enemy_ship_type = 0;
    g_world.dgroup.enemy_obj.kind = CITADEL_OBJ_KIND;
    SHIP *enemy = &g_world.game.enemy;
    enemy->picture = CITADEL_PICTURE;
    enemy->tonnage = CITADEL_TONNAGE;
    enemy->speed = 0;
    enemy->crew_min = CITADEL_CREW_MIN;
    enemy->crew_max = CITADEL_CREW_MAX;
    enemy->type = CITADEL_TYPE;
}

// The enemy's ship (CP_225 F-7): the nine views freed and cleared (TA-1.0.1.6's #165
// clarification), the weapon count 0; the citadel (crew kind 28, personality 8), or ship_load of
// type + 1 and shp<picture>s0-8 (NULL: error_exit(B6h)) with the object's kind 0.
static void enc_ship(int16_t type, int16_t *kind)
{
    for (int i = 0; i < ENEMY_VIEWS; i++) {
        if (g_sf3.enemy_ship_images[i] != NULL) {
            mem_free_wrapper(g_sf3.enemy_ship_images[i], NULL);
            g_sf3.enemy_ship_images[i] = NULL;
        }
    }
    g_world.game.enemy_weapon_count = 0;
    if (enc_citadel()) {
        citadel_ship_load(&g_world.game.enemy, g_world.game.enemy_weapons);
        *kind = CITADEL_KIND;
        g_world.game.enemy_type = CITADEL_PERSONALITY;
        return;
    }
    ship_load(&g_world.game.enemy, g_world.game.enemy_weapons, enc_s16((int32_t)type + 1));
    char name[LOOKOUT_LINE];
    for (int i = 0; i < ENEMY_VIEWS; i++) {
        snprintf(name, sizeof name, str_shp_msh_fmt, (int)g_world.game.enemy.picture, i);
        g_sf3.enemy_ship_images[i] = msh_load(name);
        if (g_sf3.enemy_ship_images[i] == NULL) {
            error_exit(ERROR_SHP);
        }
    }
    g_world.dgroup.enemy_obj.kind = 0;
}

// The air (CP_225 F-4): quality 0, then the 16-bit tonnage << 6 by the crew's half-sum (signed
// division, the shift's wrap from 512 tons kept); a half-sum of 0 is FATAL_PORT before the
// division (TA-1.0.1.8 AD-17 (b)). Personality 6 draws a d100: below 40, and not the citadel, air
// 0 of quality 3.
static void enc_air(void)
{
    SHIP *enemy = &g_world.game.enemy;
    enemy->air_quality = 0;
    int16_t half = enc_sar((int16_t)(enemy->crew_min + enemy->crew_max), 1);
    if (half == 0) {
        proc_fatal(FATAL_PORT, 0, "encounter_generate");
    }
    int16_t tons = enc_s16((int32_t)((uint32_t)(uint16_t)enemy->tonnage * AIR_SHIFT_MUL));
    enemy->air = (int16_t)(tons / half);
    if (g_world.game.enemy_type == PERSONALITY_GHOST) {
        if (ENC_DRAW(PERCENT) < AIR_NONE_BELOW && !enc_citadel()) {
            enemy->air = 0;
            enemy->air_quality = AIR_QUALITY_NONE;
        }
    }
}

// The sprite's size by tonnage (CP_225 F-5), 16-bit: above 40 tons 1500 + 33 a ton - 1320, at most
// 3500; else 1500 less 33 a ton short of 40, at least 1100.
static void enc_size(void)
{
    int16_t tons = g_world.game.enemy.tonnage;
    int16_t size = SIZE_BASE;
    if (tons > SIZE_TONS) {
        size = enc_s16((int32_t)size + enc_s16((int32_t)tons * SIZE_PER_TON) +
                       enc_s16(-(int32_t)SIZE_TONS * SIZE_PER_TON));
        if (size > ENEMY_SIZE_MAX) {
            size = ENEMY_SIZE_MAX;
        }
    } else {
        if (tons < SIZE_TONS) {
            size = enc_s16((int32_t)size - enc_s16(((int32_t)SIZE_TONS - tons) * SIZE_PER_TON));
        }
        if (size < ENEMY_SIZE_MIN) {
            size = ENEMY_SIZE_MIN;
        }
    }
    g_world.dgroup.enemy_obj.size = size;
}

// The speed and maneuver of a ship (not the citadel: CP_225 F-5): ship_speed_update with the
// enemy's level above 1000h (enemy.party is 0), speed at least 3 (signed byte); the sailing crew
// floored at 0 against crew_min SAR 2, SAR 1 and crew_min adds 3, 2 or 1; the options by the
// personality as it stands (F-6), maneuver at most 5 (signed byte); both copied.
static void enc_speed(int16_t kind)
{
    SHIP *enemy = &g_world.game.enemy;
    ship_speed_update(&g_party, enemy,
                      enc_s16((int32_t)g_world.enemy_crew.enemy_level + SPEED_LEVEL), &g_rand);
    if (enc_s8(enemy->speed) < SPEED_MIN) {
        enemy->speed = SPEED_MIN;
    }
    int16_t sailing = g_world.enemy_crew.enemy_sailing_crew;
    if (sailing < 0) {
        sailing = 0;
    }
    int16_t crew_min = enemy->crew_min;
    if (sailing < enc_sar(crew_min, 2)) {
        enemy->maneuver = enc_lo(enemy->maneuver + 3);
    } else if (sailing < enc_sar(crew_min, 1)) {
        enemy->maneuver = enc_lo(enemy->maneuver + 2);
    } else if (sailing < crew_min) {
        enemy->maneuver = enc_lo(enemy->maneuver + 1);
    }
    enemy_ship_options_roll(enemy, g_world.game.enemy_type, kind, &g_rand);
    if (enc_s8(enemy->maneuver) > MANEUVER_MAX) {
        enemy->maneuver = MANEUVER_MAX;
    }
    g_world.game.enemy_speed = enemy->speed;
    g_world.game.enemy_maneuver = enemy->maneuver;
}

// The morale (CP_225 F-5), a 16-bit sum: the hulls, the crews, the levels (the enemy's
// sign-extended, ours zero-extended), twice the attack bytes and the AC bytes (sign-extended).
static void enc_morale(void)
{
    SF3_GAME *g = &g_world.game;
    int16_t m = 0;
    m = enc_s16((int32_t)m + enc_s16((int32_t)g->enemy.hull - g->ship.hull));
    m = enc_s16((int32_t)m +
                enc_s16((int32_t)g_world.enemy_crew.enemy_crew_alive - g_party.crew_alive));
    m = enc_s16((int32_t)m + enc_s16((int32_t)enc_s8(g->enemy_avg_level) - g_party.avg_level));
    m = enc_s16((int32_t)m + enc_s16(((int32_t)g->crew_attack - g->enemy_crew_attack) * 2));
    m = enc_s16((int32_t)m + enc_s16((int32_t)g->crew_ac - g->enemy_crew_ac));
    g->enemy_morale = m;
}

// The hostility and the starting tactic (CP_225 F-2, F-5): personalities 0 and 1 a draw of 75,
// the others 15 + a draw of 85; the table's byte at our ship's picture x 29 + kind (an index past
// the 348 bytes is FATAL_PORT before the read: TA-1.0.1.8 AD-17 (c)); a kind above 11 adds morale /
// 3; hostility_start; the tactic by < 31 and < 67.
static void enc_hostility(int16_t kind)
{
    SF3_GAME *g = &g_world.game;
    if (g->enemy_type == 1 || g->enemy_type == 0) {
        g->hostility = ENC_DRAW(HOSTILITY_CALM_SPAN);
    } else {
        g->hostility = enc_s16((int32_t)ENC_DRAW(HOSTILITY_SPAN) + HOSTILITY_BASE);
    }
    int16_t at = enc_s16((int32_t)g->ship.picture * HOSTILITY_KINDS + kind);
    if ((uint16_t)at >= HOSTILITY_SIZE) {
        proc_fatal(FATAL_PORT, 0, "encounter_generate");
    }
    g->hostility = enc_s16((int32_t)g->hostility + g_hostility_table[at]);
    if (kind > KIND_MORALE_ABOVE) {
        g->hostility = enc_s16((int32_t)g->hostility + g->enemy_morale / MORALE_DIV);
    }
    g->hostility_start = g->hostility;
    if (g->hostility < TACTIC_EVADE_BELOW) {
        g->enemy_tactic = TACTIC_3;
    } else if (g->hostility < TACTIC_WARY_BELOW) {
        g->enemy_tactic = TACTIC_2;
    } else {
        g->enemy_tactic = TACTIC_ATTACK;
    }
}

// The personality's switch (CP_225 F-5; the docs' table), on enemy_type at most 11 (unsigned).
static void enc_tactic(void)
{
    SF3_GAME *g = &g_world.game;
    if (g->enemy_type > PERSONALITY_MAX) {
        return;
    }
    switch (g->enemy_type) {
    default: // 0, 1
        if (g->enemy_morale < 0 && g->enemy_tactic == TACTIC_ATTACK) {
            g->enemy_tactic = TACTIC_FLEE;
        }
        break;
    case 2:
    case 10:
        if (g->enemy_morale < MORALE_SOLDIER_BELOW && g->enemy_tactic == TACTIC_ATTACK) {
            g->enemy_tactic = TACTIC_FLEE;
        }
        break;
    case 3:
        if (g->enemy_morale < MORALE_MERCHANT_BELOW && g->enemy_tactic == TACTIC_ATTACK) {
            g->enemy_tactic = TACTIC_FLEE;
        }
        if (g->enemy_morale > MORALE_HIGH_ABOVE) {
            g->enemy_tactic = TACTIC_1;
        }
        if (g->enemy_tactic == TACTIC_2 || g->enemy_tactic == TACTIC_3) {
            if (ENC_DRAW(PERCENT) < MERCHANT_RUN_BELOW) {
                g->enemy_tactic = TACTIC_5;
            }
        }
        break;
    case 4:
        if (g->enemy_morale > MORALE_HIGH_ABOVE) {
            g->enemy_tactic = ENC_DRAW(PERCENT) < HALF_CHANCE ? TACTIC_ATTACK : TACTIC_1;
        }
        if (g_world.dgroup.story_stage == STORY_FIRST) {
            g->hostility = STORY_FIRST_HOSTILITY;
            g->enemy_tactic = TACTIC_3;
        }
        break;
    case 5: {
        int16_t d = ENC_DRAW(PERCENT);
        if (d > TRADER_TACTIC_AT_MOST) {
            g->enemy_tactic = TACTIC_ATTACK;
        } else if (d > TRADER_FLEE_AT_MOST) {
            g->enemy_tactic = TACTIC_5;
        } else {
            g->enemy_tactic = TACTIC_1;
        }
        break;
    }
    case 6:
        g->enemy_tactic = TACTIC_6;
        for (int i = 0; i < SHIP_WEAPONS; i++) {
            g->enemy_weapons[i].flags = 0;
            g->enemy.slots[i].item = 0;
        }
        g->enemy.helm = 0;
        break;
    case 7:
        g->enemy.helm = 0;
        g->enemy_tactic = TACTIC_6;
        break;
    case 8:
        g->enemy_tactic = TACTIC_6;
        break;
    case 9:
        g->enemy_tactic = TACTIC_1;
        break;
    case 11:
        break;
    }
}

// The placement (CP_225 F-8): our x, y 0; the enemy's speed its byte (helm 0: 1 + a draw of 3;
// the citadel 0), alt and view 0, our system square and cell; 2000-3999 away on each axis (a d100
// below 50 the plus side, 32-bit), not spelljamming; its heading toward us by fix_asin of the
// low word of (dx << 12) / dist_approx, by quadrant; a spelljamming ship's speed back to its byte,
// spelljam_set_mode(0), the autopilot off. Returns the heading.
static uint16_t enc_place(void)
{
    WorldDgroup *d = &g_world.dgroup;
    SPACE_OBJECT *ship = &d->ship_obj;
    SPACE_OBJECT *enemy = &d->enemy_obj;
    ship->pos.x = 0;
    ship->pos.y = 0;
    enemy->speed = enc_s8(g_world.game.enemy.speed);
    if (g_world.game.enemy.helm == 0) {
        enemy->speed = (int16_t)(ENC_DRAW(DRIFT_SPAN) + 1);
    }
    if (enc_citadel()) {
        enemy->speed = 0;
    }
    enemy->alt = 0;
    enemy->view = 0;
    enemy->pos.sys_x = ship->pos.sys_x;
    enemy->pos.sys_y = ship->pos.sys_y;
    enemy->pos.cell_x = ship->pos.cell_x;
    enemy->pos.cell_y = ship->pos.cell_y;
    int32_t off[2];
    for (int k = 0; k < 2; k++) {
        if (ENC_DRAW(PERCENT) < HALF_CHANCE) {
            off[k] = (int32_t)ENC_DRAW(PLACE_SPAN) + PLACE_MIN;
        } else {
            off[k] = -(int32_t)PLACE_MIN - ENC_DRAW(PLACE_SPAN);
        }
    }
    enemy->pos.x = enc_s32((uint32_t)ship->pos.x + (uint32_t)off[0]);
    enemy->pos.y = enc_s32((uint32_t)ship->pos.y + (uint32_t)off[1]);
    enemy->spelljamming = 0;
    int32_t dx = enc_s32((uint32_t)ship->pos.x - (uint32_t)enemy->pos.x);
    int32_t dy = enc_s32((uint32_t)ship->pos.y - (uint32_t)enemy->pos.y);
    int32_t dist = dist_approx(dx, dy);
    int32_t q = enc_s32((uint32_t)dx << ASIN_SHIFT) / dist;
    uint16_t w = (uint16_t)((uint32_t)q & 0xFFFFu);
    uint16_t a;
    if (w >= 0x8000u) {
        a = (uint16_t)(0u - (uint16_t)fix_asin((uint16_t)(0u - w)));
    } else {
        a = (uint16_t)fix_asin(w);
    }
    if (dx <= 0 && dy < 0) {
        a = (uint16_t)(QUARTER_TURN - a);
    } else if (dx < 0 && dy >= 0) {
        a = (uint16_t)(a + HALF_TURN);
    } else if (dx > 0 && dy < 0) {
        a = (uint16_t)(QUARTER_TURN - a);
    }
    if (ship->spelljamming != 0) {
        ship->speed = enc_s8(g_world.game.ship.speed);
    }
    spelljam_set_mode(0);
    d->autopilot = 0;
    enemy->heading = (int16_t)(a & HEADING_MASK);
    return (uint16_t)(a & HEADING_MASK);
}

// The lookout (CP_225 F-9; only with bridge position 5 filled: GD-1.0.1 §13's kept item, the
// mission's draw included): "CAPTAIN! SHIP OFF THE %s." in colour 4 by the bearing rounded with
// +20h; a mission ship's tactic by a d100 (below 50 0, else 1) and its kind ("ITS A " with the
// kind's leading space: two spaces, GD-1.0.1 RL-1; or the ghost line); the citadel's line in 0Fh.
static void enc_lookout(uint16_t heading)
{
    if (g_party.crew_positions[POSITION_LOOKOUT] == 0) {
        return;
    }
    uint16_t rel = (uint16_t)((((heading + BEARING_ROUND) & HEADING_MASK) + QUARTER_TURN -
                               (uint16_t)g_world.dgroup.ship_obj.heading) &
                              HEADING_MASK);
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_ship_off_fmt,
             g_bearing_names[rel >> BEARING_SHIFT]);
    textwin_print(g_sprintf_buf, COLOR_LOOKOUT);
    SF3_GAME *g = &g_world.game;
    if (g->mission_encounter != 0) {
        g->enemy_tactic = ENC_DRAW(PERCENT) < HALF_CHANCE ? TACTIC_ATTACK : TACTIC_1;
        char line[LOOKOUT_LINE];
        if ((g->mission.flags & MISSION_GHOST) != 0) {
            snprintf(line, sizeof line, "%s", str_ghost_ship);
        } else {
            const char *kind = str_kind_pirate;
            if ((g->mission.flags & MISSION_NEOGI) != 0) {
                kind = str_kind_neogi;
            } else if ((g->mission.flags & MISSION_SLAVER) != 0) {
                kind = str_kind_slaver;
            }
            snprintf(line, sizeof line, "%s%s%s", str_its_a, kind, str_ghost_ship + GHOST_TAIL_AT);
        }
        textwin_print(line, COLOR_LOOKOUT);
    }
    if (enc_citadel()) {
        textwin_print((char *)str_dwarven_citadel, COLOR_CITADEL);
    }
}

// TA-1.0.1.8 §4.3 (CP_225 D-3; F-1-F-9): the enemy of a new encounter in OVL02's order: the
// personality, the ship type and crew kind, enemy_present, enemy_ship_type type + 1; the ship
// (enc_ship); the crew, helm and cargo, each on the personality as it then stands (F-6); the air,
// the size, enemy.party 0; a ship's speed and maneuver; the morale, the hostility and the tactic
// with the personality's switch; enemy_helm 0; ship types 4 and 7 against the sceptre, and story
// stage 9, tactic 3 and hostility 20; the placement and the lookout. Draws only from g_rand, every
// one of its own named encounter_generate. The stack copies of the two tables, which give the
// const tables' bytes, and the decompile's closing restore of the enemy's x, y (no store in the
// code) are not ported (F-1).
// Original: SF3 encounter_generate (OVL02:01BA)
void encounter_generate(void)
{
    SJ_TRACE_FN();
    SF3_GAME *g = &g_world.game;
    g->enemy_type = enc_lo(enemy_personality_roll(&g_world, &g_sf3, &g_rand));
    int16_t kind = 0;
    int16_t type = enemy_ship_roll(&g_world, g->enemy_type, &kind, &g_rand);
    g_world.dgroup.enemy_present = 1;
    g_world.dgroup.enemy_ship_type = enc_lo((int32_t)type + 1);
    enc_ship(type, &kind);
    enemy_crew_generate(&g_world, kind, g->enemy_type, &g_rand);
    enemy_helm_roll(&g->enemy, kind, g->enemy_type, &g_rand);
    enemy_cargo_generate(&g_world, g_world.enemy_crew.enemy_treasure_level, g->enemy_type, &g_rand);
    enc_air();
    enc_size();
    g->enemy.party = 0;
    if (!enc_citadel()) {
        enc_speed(kind);
    }
    enc_morale();
    enc_hostility(kind);
    enc_tactic();
    g->enemy_helm = 0;
    uint8_t ship_type = g_world.dgroup.enemy_ship_type;
    if ((ship_type == SCEPTRE_SHIP_A || ship_type == SCEPTRE_SHIP_B) &&
        captain_has_sceptre() != 0) {
        g->enemy_tactic = TACTIC_3;
        g->hostility = FORCED_HOSTILITY;
    }
    if (g_world.dgroup.story_stage == STORY_TRUCE) {
        g->enemy_tactic = TACTIC_3;
        g->hostility = FORCED_HOSTILITY;
    }
    enc_lookout(enc_place());
}

// TA-1.0.1.8 §4.3, §4.4 (CP_225 D-4; F-10): the 10 officers' hit points into w's crew_hp[0-9]; the
// helmsman (party's bridge position 2, zero-extended, against each officer's 16-bit id: an empty
// position matches an officer of id 0) loses his memorized spells; GD-1.0.1 PD-52 (GD-1.0.1
// AC-32): each officer's own conditions cleared, once. Then DEFAULT.CRW (error_exit(235h)
// without it): its count word read into a word set to 0, and per record i (i < count, signed) at
// (16-bit i x 20Ch) + 2 the hit points into crew_hp[10 + i], the conditions cleared and the record
// written back, a short read keeping the previous record's bytes (the buffer starts zeroed).
// GD-1.0.1 PD-68 (TA-1.0.1.8 AD-9): a slot past crew_hp's 120 words is FATAL_PORT before any of
// its record's steps. A rule function: reads and writes only w, party and the file.
// Original: SF3 combat_crew_hp_load (OVL02:0E40)
void combat_crew_hp_load(World *w, PARTY *party)
{
    SJ_TRACE_FN();
    int16_t slot = 0;
    for (int i = 0; i < OFFICERS; i++) {
        CHARACTER *officer = &party->crew[i];
        if ((uint16_t)party->crew_positions[POSITION_HELM] == (uint16_t)officer->id) {
            memset(officer->mage_memorized, 0, sizeof officer->mage_memorized);
            memset(officer->cleric_memorized, 0, sizeof officer->cleric_memorized);
        }
        w->game.crew_hp[slot] = officer->hp;
        memset(officer->conditions, 0, sizeof officer->conditions);
        slot++;
    }
    FILEOBJ *f = file_open(str_crew_hp_default_crw, str_crew_hp_mode_r);
    if (f == NULL) {
        error_exit(ERROR_CRW);
    }
    uint8_t word[COUNT_WORD] = {0, 0};
    (void)file_read(f, word, COUNT_WORD);
    int16_t count = enc_s16((int32_t)word[0] | ((int32_t)word[1] << 8));
    uint8_t rec[CREW_RECORD] = {0};
    for (int16_t i = 0; i < count; i++) {
        if (slot >= CREW_HP_SLOTS) {
            proc_fatal(FATAL_PORT, 0, "combat_crew_hp_load");
        }
        int32_t at = (int32_t)(uint16_t)((uint32_t)(uint16_t)i * CREW_RECORD) + COUNT_WORD;
        (void)file_seek(f, at, 0);
        (void)file_read(f, rec, CREW_RECORD);
        w->game.crew_hp[slot] =
            enc_s16((int32_t)rec[RECORD_HP_AT] | ((int32_t)rec[RECORD_HP_AT + 1] << 8));
        memset(rec + RECORD_CONDITIONS_AT, 0, RECORD_CONDITIONS);
        (void)file_seek(f, at, 0);
        (void)file_write(f, rec, CREW_RECORD);
        slot++;
    }
    file_close(f);
}

// TA-1.0.1.8 §4.1, §4.3 (CP_225 D-5; F-3, F-11): not docking, the enemy crew table's every entry
// cleared (TA-1.0.1.8 §4.1); the screen and "GENERATING ENCOUNTER"; combat_state 1, the enemy not
// destroyed, normal flight; the rest, encounter_generate and combat_crew_hp_load; the combat
// fields reset, the four hit and damage counters (the decompile's "g_hostility_table + i + A4h"
// is hits_dealt[i]), our loaded weapons ready (-10); the enemy's timers, its distance 2000;
// view_frame_draw; the encounter's crews and hull; the log's entry (the citadel's line with the
// story's argument 0 and trigger 1, else the class name of the enemy's picture: one past the 12
// is FATAL_PORT before the read, TA-1.0.1.8 AD-17 (c)); the combat song (story stage 9: song 1);
// the box closed; the combat buttons after the panel (no panel, where the original wrote through
// NULL, is FATAL_PORT before the write: GD-1.0.1 RL-4), the dispatcher reset, the buttons drawn,
// combat_panel_setup. The four self-copies of the code (CP_225 F-1) are not ported.
// Original: SF3 encounter_start (OVL02:0FCF)
void encounter_start(void)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &g_world.dgroup;
    if (d->docking != 0) {
        return;
    }
    for (int i = 0; i < WORLD_ENEMY_CREW_HP_SLOTS; i++) {
        g_world.enemy_crew_hp[i] = 0;
    }
    mouse_hide();
    drawbuf_present();
    button_panel_redraw();
    gui_status_box(str_generating_encounter, COLOR_BOX, 0, 0);
    d->combat_state = COMBAT_ACTIVE;
    d->enemy_destroyed = 0;
    spelljam_set_mode(0);
    crew_heal_travel_days(&g_world, &g_party);
    encounter_generate();
    combat_crew_hp_load(&g_world, &g_party);
    SF3_GAME *g = &g_world.game;
    g->enemy_maneuver_penalty = 0;
    g->enemy_speed_penalty = 0;
    g->rigging_hits_taken = 0;
    g->rigging_hits_dealt = 0;
    g->ram_order = 0;
    g->enemy_badly_damaged = 0;
    g->enemy_fire = 0;
    g->enemy_grapple_lines = 0;
    g->grapple_lines = 0;
    for (int i = 0; i < HIT_COUNTERS; i++) {
        g->hits_dealt[i] = 0;
        g->damage_dealt[i] = 0;
    }
    for (int i = 0; i < SHIP_WEAPONS; i++) {
        if (g->weapons[i].id != 0) {
            g->weapons[i].fired_min = WEAPON_READY;
            g->weapons[i].fired_sec = WEAPON_READY;
        }
    }
    g->flags = 0;
    g->fight_started = 0;
    g->hailed = 0;
    g->talked_out = 0;
    g->enemy_intent = 0;
    g->enemy_fired = 0;
    g->enemy_tactic_time = enc_s32(d->frame_count);
    d->enemy_dist = ENEMY_DIST;
    g->enemy_helm_frame = d->frame_count;
    view_frame_draw();
    g_party.encounter_crew = g_party.crew_alive;
    g_world.enemy_crew.enemy_crew_count = g_world.enemy_crew.enemy_crew_alive;
    g->encounter_hull = g->ship.hull;
    caplog_entry_begin(&g_world);
    if (enc_citadel()) {
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, "%s", str_log_citadel);
        d->story_arg = 0;
        d->story_trigger = STORY_LOG_TRIGGER;
    } else {
        if (g->enemy.picture >= SHIP_CLASSES) {
            proc_fatal(FATAL_PORT, 0, "encounter_start");
        }
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_log_encountered_fmt,
                 g_ship_class_names[g->enemy.picture]);
    }
    caplog_append(g_sprintf_buf);
    if (d->travel_song != SONG_COMBAT) {
        mel_music_stop();
        d->travel_song = SONG_COMBAT;
    }
    if (d->story_stage == STORY_TRUCE) {
        d->travel_song = SONG_TRUCE;
    }
    gui_status_box(NULL, COLOR_BOX_CLOSE, 0, 0);
    if (g_panel_last_button == NULL) {
        proc_fatal(FATAL_PORT, 0, "encounter_start");
    }
    g_panel_last_button->next = g_sf3.combat_buttons;
    (void)gui_dispatch(g_screen_buttons, NULL, NULL, -1);
    gui_redraw_buttons(g_sf3.combat_buttons);
    combat_panel_setup();
    mouse_show();
}

// [DR-1.0.1 #247] Item id into the captain's first empty slot (id 0), the 16th overwritten when
// none is (GD-1.0.1 RL-1; CP_247 F-4): his 16 items read into a "view itm mn" block (none:
// error_exit(31h), the original's own), item_read(id), written back. TA-1.0.1.8 AD-17 (d): the
// original's item local is uninitialised; the port zeroes it, so an id past ITEMS.ITM's end gives
// a zero item with the fired counters -10 (the shipped game passes only 125). No draw, no global.
// Original: SF3 captain_add_item (OVL02:0000)
void captain_add_item(int16_t id)
{
    SJ_TRACE_FN();
    ITEM *items = mem_alloc(str_add_item_view_itm_mn, (uint32_t)(CAPTAIN_ITEMS * sizeof(ITEM)));
    if (items == NULL) {
        error_exit(ERROR_ADD_ITEM_BLOCK);
    }
    crew_items_read(items, 0);
    int16_t i = 0;
    while (i < CAPTAIN_ITEMS && items[i].id != 0) {
        i++;
    }
    if (i == CAPTAIN_ITEMS) {
        i = CAPTAIN_ITEMS - 1;
    }
    ITEM item;
    memset(&item, 0, sizeof item);
    item_read(id, &item);
    items[i] = item;
    crew_items_write(items, 0);
    mem_free(items, NULL);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
