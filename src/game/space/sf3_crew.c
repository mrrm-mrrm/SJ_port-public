// [DR-1.0.1 #161] game/space: the crew and the ship (TA-1.0.1.6 §4.1, §4.2, §4.6, §12 seam 3, AD-1,
// AD-3, AD-6, AD-8; GD-1.0.1 RL-1, RL-4, RL-5, PD-68; IP-1.0.1.6 §1; coding plan CP_161 D-1 to
// D-7): crew_census, ship_crew_update, ship_speed_update, crew_heal_travel_days and char_level_up
// (the rule functions of TA-1.0.1.6 §4.6) and crew_advance_levels, with g_con_hp_bonus and the
// strings only these read (TA-1.0.1.6 §4.2). SJ_decomp src/sf3/OVL26.c, CODE_0BC5.c, CODE_09FC.c,
// OVL00.c and SF3's disassembly (linear 6A2F0-6A692, 1EF55-1F0E9, 1F0EA-1F2CF with its jump table
// at CS:3640, 1B628-1B80D, 4C438-4C739, 4C73A-4C993); docs/game/sf3-ports.md "The crew census",
// docs/game/sf3-combat.md "The crew and the ship", docs/game/sf3-encounters.md "Levels on docking",
// docs/game/sf3-navigation.md, docs/formats/CHR.md "The party file".
// [DR-1.0.1 #247] spell_is_unlearnable and mage_learn_level_spells with g_unlearnable_spells,
// g_spells_per_level and g_mage_spell_ranges (TA-1.0.1.8 §4.2, §4.3; IP-1.0.1.8 T-6.1; CP_247
// D-1): OVL00.c, SF3's disassembly 4C308-4C437.
#include "game/space/space.h"
#include "space_internal.h"

#include "engine/files/files.h"
#include "engine/gui/gui.h"
#include "engine/mem/mem.h"
#include "engine/proc/proc.h"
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

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// The table and the strings, each under its original name with its DGROUP offset (TA-1.0.1.6
// §4.2; CP_161 D-1). 105D: the original's 18 entries, then 10 and 20 for CON 18 and 19, which the
// original read from g_orbit_port_numbers behind it (GD-1.0.1 RL-5; TA-1.0.1.6 AD-8 (e)).
static const int8_t g_con_hp_bonus[20] = {0, -3, -2, -2, -1, -1, -1, 0, 0,  0,
                                          0, 0,  0,  0,  0,  1,  2,  2, 10, 20};
_Static_assert(sizeof g_con_hp_bonus / sizeof g_con_hp_bonus[0] == 20, "105D");
// [DR-1.0.1 #247] The spell tables (TA-1.0.1.8 §4.2; CP_247 D-1, F-6): the unlearnable spells with
// their 0 terminator (1042), the spell levels a mage learns at each level (1051, moved from
// space_internal.h: its only reader), each spell level's low (inclusive) and high (exclusive)
// spell number (2BFC, SF3's own copy).
static const uint8_t g_unlearnable_spells[15] = {1,  2,  9,  15, 16, 28, 29, 30,
                                                 33, 48, 50, 60, 65, 67, 0}; /* 1042 */
_Static_assert(sizeof g_unlearnable_spells / sizeof g_unlearnable_spells[0] == 15, "1042");
static const uint8_t g_spells_per_level[12] = {0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 5}; /* 1051 */
_Static_assert(sizeof g_spells_per_level / sizeof g_spells_per_level[0] == 12, "1051");
static const uint8_t g_mage_spell_ranges[10] = {0, 19, 19, 35, 35, 50, 50, 63, 63, 69}; /* 2BFC */
_Static_assert(sizeof g_mage_spell_ranges / sizeof g_mage_spell_ranges[0] == 10, "2BFC");
SPACE_STRING(str_census_block, 8, "p items");                       /* 341A */
SPACE_STRING(str_census_default_crw, 12, "default.crw");            /* 3422 */
SPACE_STRING(str_census_mode_r, 2, "r");                            /* 342E */
SPACE_STRING(str_crew_gain_level_fmt, 22, "%d CREW GAIN A LEVEL."); /* 10D4 */
SPACE_STRING(str_gains_level_fmt, 19, "%s, GAINS A LEVEL!");        /* 1100 */
SPACE_STRING(str_heal_default_crw, 12, "default.crw");              /* 06FA */
SPACE_STRING(str_levelup_default_crw, 12, "default.crw");           /* 10C6 */
SPACE_STRING(str_levelup_default_pty, 12, "default.pty");           /* 1113 */
SPACE_STRING(str_levelup_mode_r, 2, "r");                           /* 10D2 */
SPACE_STRING(str_you_gain_level_fmt, 22, "%s, YOU GAIN A LEVEL!");  /* 10EA */

// The crew file (DEFAULT.CRW: a count word the original never reads, then 20Ch-byte records), the
// 10 officers and their 16 items, the 6 bridge positions, the ship's 10 weapon slots; the crew
// hit-point table of 120 words (10 officers, then at most 110 living sailors: GD-1.0.1 PD-68).
enum {
    CRW_FIRST = 2,
    OFFICERS = 10,
    OFFICER_ITEMS = 16,
    POSITIONS = 6,
    SLOTS = 10,
    CREW_HP_SLOTS = 120,
    ERROR_NO_BLOCK = 0x30
};
_Static_assert(sizeof g_world.game.crew_hp / sizeof g_world.game.crew_hp[0] == CREW_HP_SLOTS,
               "crew_hp");

// The census (CP_161 C-1): the crew's damage 8; a bow or crossbow is an item id above 28 and below
// 35.
enum { CREW_DAMAGE = 8, BOW_ABOVE = 28, BOW_BELOW = 35 };

// ship_crew_update (C-2): the maneuver's cap 5; the shortfall's 6 rounds; a weapon left without
// crew waits 60, one short of crew 2 more.
enum { MANEUVER_MAX = 5, ROUNDS = 6, TIMER_UNMANNED = 60, TIMER_SHORT = 2 };

// ship_speed_update (C-3): the helmsman's position; an enemy's penalty above 1000h carries its
// level; the draws' range 8000h, the 80 % test and its levels 5 + r x 6 or r x 15 / 8000h.
enum {
    POSITION_HELM = 2,
    PENALTY_LEVEL = 0x1000,
    RAND_RANGE = 0x8000,
    PERCENT = 100,
    LOW_LEVEL_CHANCE = 80,
    LEVEL_BASE = 5,
    LEVEL_LOW_SPAN = 6,
    LEVEL_HIGH_SPAN = 15
};

// crew_heal_travel_days (C-4): a member at -10 or below is dead and not healed.
enum { HP_DEAD = -10 };

// char_level_up (C-5): the cap at level 10 (a cleric 9), the dice's sides, CON above 16's extra
// point, the xp steps of 500 + r x 500 / 8000h; crew_advance_levels (C-6): xp / 100 to the pool,
// the box's colour.
enum {
    LEVEL_CAP = 10,
    CLERIC_LEVEL_CAP = 9,
    CLASS_CLERIC = 0x01,
    CLASS_FIGHTER = 0x04,
    CLASS_PALADIN = 0x08,
    CLASS_RANGER = 0x10,
    CLASS_MAGE = 0x20,
    CLASS_THIEF = 0x40,
    SIDES_FIGHTER = 10,
    SIDES_CLERIC = 8,
    SIDES_MAGE = 4,
    SIDES_THIEF = 6,
    CON_INDEX = 3,
    CON_EXTRA_ABOVE = 16,
    XP_STEP = 500,
    POOL_DIVISOR = 100,
    COLOR_BOX = 0x20
};

// A name copied NUL-ended (CP_152 D-5).
enum { NAME_SIZE = sizeof g_party.crew[0].name };

// The 8-, 16- and 32-bit wraps the original's registers make, without an implementation-defined
// conversion (CODE_GUIDELINE; as sf3_jam.c's).
static int8_t crew_s8(uint8_t v) { return v < 0x80u ? (int8_t)v : (int8_t)((int16_t)v - 0x100); }

static int16_t crew_s16(int32_t v)
{
    uint16_t u = (uint16_t)((uint32_t)v & 0xFFFFu);
    return u < 0x8000u ? (int16_t)u : (int16_t)((int32_t)u - 0x10000);
}

static int32_t crew_add32(int32_t a, int32_t b)
{
    uint32_t u = (uint32_t)a + (uint32_t)b;
    return u < 0x80000000u ? (int32_t)u : -(int32_t)~u - 1;
}

// The low byte of a value, as a register's AL.
static uint8_t crew_lo(int32_t v) { return (uint8_t)((uint32_t)v & 0xFFu); }

// One 20Ch-byte record at the file's position into rec; false when fewer bytes were read.
static bool crew_rec_read(FILEOBJ *f, CHARACTER *rec)
{
    uint8_t buf[CHARACTER_SIZE];
    if (file_read(f, buf, CHARACTER_SIZE) != CHARACTER_SIZE) {
        return false;
    }
    world_character_read(buf, rec);
    return true;
}

// rec written at the file's position (the codec gives back every byte read: world.h).
static void crew_rec_write(FILEOBJ *f, const CHARACTER *rec)
{
    uint8_t buf[CHARACTER_SIZE];
    world_character_write(rec, buf);
    file_write(f, buf, CHARACTER_SIZE);
}

// The original's loops end when a seek's high word is nonzero (file_seek's -1); true when it is 0.
static bool crew_seek(FILEOBJ *f, int32_t offset)
{
    return ((uint32_t)file_seek(f, offset, 0) >> 16) == 0u;
}

// The offset of record i of the crew file.
static int32_t crew_rec_offset(int16_t i) { return (int32_t)i * CHARACTER_SIZE + CRW_FIRST; }

// The census (CP_161 C-1, C-7; TA-1.0.1.6 AD-6, AD-8; GD-1.0.1 PD-68): the officers alive (their
// items read, AC and THAC0 updated) and the crew file's living sailors (THAC0 only) counted, the
// archers, the averages by a 16-bit division truncating toward zero, the crew hit-point table, the
// split into gunners, sailing crew and spare. GD:RL-4 (AD-8): a crew file that cannot be opened
// (the original read through NULL) and nobody alive (its division by 0) are FATAL_PORT, and so is
// a 111th living sailor, whose hit points the original wrote past the table into enemy_crew_hp
// (GD:PD-68: every place sailors join stops at 110, so the port's own saves never hold more).
// Original: SF3 crew_census (OVL26:0000)
void crew_census(World *w, PARTY *party)
{
    SJ_TRACE_FN();
    SF3_GAME *game = &w->game;
    game->crew_damage = CREW_DAMAGE;
    game->archers = 0;
    int16_t ac_sum = 0;
    game->crew_attack = 0;
    int16_t thac0_sum = 0;
    game->crew_ac = 0;
    int16_t count = 0;
    ITEM *items = mem_alloc(str_census_block, (uint32_t)(OFFICER_ITEMS * sizeof(ITEM)));
    if (items == NULL) {
        error_exit(ERROR_NO_BLOCK);
    }
    for (int16_t i = 0; i < OFFICERS; i++) {
        CHARACTER *ch = &party->crew[i];
        if (ch->hp > 0) {
            count = crew_s16(count + 1);
            for (int j = 0; j < OFFICER_ITEMS; j++) {
                if (ch->item_ids[j] > BOW_ABOVE && ch->item_ids[j] < BOW_BELOW) {
                    game->archers = crew_lo(game->archers + 1);
                }
            }
            crew_items_read(items, i);
            char_update_ac(ch, items);
            char_update_thac0(ch);
            thac0_sum = crew_s16(thac0_sum + ch->thac0);
            ac_sum = crew_s16(ac_sum + ch->ac_bonus);
        }
    }
    mem_free(items, NULL);
    party->officers_alive = count;
    FILEOBJ *f = file_open(str_census_default_crw, str_census_mode_r);
    if (f == NULL) {
        proc_fatal(FATAL_PORT, 0, "crew_census");
    }
    CHARACTER rec;
    bool seek_ok = crew_seek(f, CRW_FIRST);
    while (crew_rec_read(f, &rec) && seek_ok) {
        if (rec.hp > 0) {
            count = crew_s16(count + 1);
            for (int j = 0; j < OFFICER_ITEMS; j++) {
                if (rec.item_ids[j] > BOW_ABOVE && rec.item_ids[j] < BOW_BELOW) {
                    game->archers = crew_lo(game->archers + 1);
                }
            }
            char_update_thac0(&rec);
            thac0_sum = crew_s16(thac0_sum + rec.thac0);
            ac_sum = crew_s16(ac_sum + rec.ac_bonus);
        }
    }
    if (count == 0) {
        proc_fatal(FATAL_PORT, 0, "crew_census");
    }
    game->crew_attack = crew_s8(crew_lo(thac0_sum / count));
    game->crew_ac = crew_s8(crew_lo(ac_sum / count));
    int16_t slot = 0;
    for (; slot < OFFICERS; slot++) {
        game->crew_hp[slot] = party->crew[slot].hp;
    }
    seek_ok = crew_seek(f, CRW_FIRST);
    while (crew_rec_read(f, &rec) && seek_ok) {
        if (rec.hp > 0) {
            if (slot >= CREW_HP_SLOTS) {
                proc_fatal(FATAL_PORT, 0, "crew_census");
            }
            game->crew_hp[slot] = rec.hp;
            slot++;
        }
    }
    file_close(f);
    party->sailor_chain = 0;
    party->crew_alive = count;
    int16_t filled = 0;
    for (int i = 0; i < POSITIONS; i++) {
        if (party->crew_positions[i] != 0) {
            filled++;
        }
    }
    party->spare_crew = crew_s16(count - filled);
    int16_t needed = 0;
    for (int i = 0; i < SLOTS; i++) {
        if (game->ship.slots[i].item != 0) {
            needed = crew_s16(needed + game->ship.slots[i].crew);
        }
    }
    party->gunners_needed = needed;
    if (needed > party->spare_crew) {
        party->gunners = party->spare_crew;
        party->spare_crew = 0;
    } else {
        party->gunners = needed;
        party->spare_crew = crew_s16(party->spare_crew - needed);
    }
    int16_t crew_min = game->ship.crew_min;
    if (crew_min > party->spare_crew) {
        party->sailing_crew = party->spare_crew;
        party->spare_crew = 0;
    } else {
        party->sailing_crew = crew_min;
        party->spare_crew = crew_s16(party->spare_crew - crew_min);
    }
    game->ship.crew = crew_lo(party->spare_crew + party->gunners + party->sailing_crew);
}

// The ship's maneuver from its sailing crew and the penalty, then w's weapon timers from the
// gunners (CP_161 C-2; TA-1.0.1.6 AD-3, AD-6): a ship whose unknown_196 is 0 and whose party is
// nonzero takes maneuver_base, + 3 below a quarter of crew_min, + 2 below half, + 1 below it, then
// the penalty's low byte, capped at 5 (signed); w's timers always, from w's own ship (the passed
// ship's slots are never read): each installed weapon's crew byte, and while the crew words exceed
// the gunners up to 6 rounds take one man each from the weapons in turn, a weapon left with none
// waiting 60, another 2 more.
// Original: SF3 ship_crew_update (CODE_0BC5:32C5)
void ship_crew_update(World *w, PARTY *party, SHIP *ship, int16_t maneuver_penalty)
{
    SJ_TRACE_FN();
    if (ship->unknown_196 == 0 && ship->party != 0u) {
        ship->maneuver = ship->maneuver_base;
        int16_t crew_min = ship->crew_min;
        if ((crew_min >> 2) > party->sailing_crew) {
            ship->maneuver = crew_lo(ship->maneuver + 3);
        } else if ((crew_min >> 1) > party->sailing_crew) {
            ship->maneuver = crew_lo(ship->maneuver + 2);
        } else if (crew_min > party->sailing_crew) {
            ship->maneuver = crew_lo(ship->maneuver + 1);
        }
        ship->maneuver = crew_lo(ship->maneuver + crew_lo(maneuver_penalty));
        if (crew_s8(ship->maneuver) > MANEUVER_MAX) {
            ship->maneuver = MANEUVER_MAX;
        }
    }
    SF3_GAME *game = &w->game;
    uint8_t crew[SLOTS];
    for (int i = 0; i < SLOTS; i++) {
        game->weapon_timers[i] = 0;
        crew[i] = 0;
    }
    int16_t total = 0;
    for (int i = 0; i < SLOTS; i++) {
        if (game->ship.slots[i].item != 0) {
            crew[i] = crew_lo(game->ship.slots[i].crew);
            total = crew_s16(total + game->ship.slots[i].crew);
        }
    }
    if (total > party->gunners) {
        int16_t shortfall = crew_s16(total - party->gunners);
        for (int round = 0; shortfall != 0 && round < ROUNDS; round++) {
            for (int i = 0; i < SLOTS && shortfall != 0; i++) {
                if (crew[i] != 0) {
                    crew[i]--;
                    shortfall = crew_s16(shortfall - 1);
                    if (crew[i] == 0) {
                        game->weapon_timers[i] = TIMER_UNMANNED;
                    } else {
                        game->weapon_timers[i] = crew_lo(game->weapon_timers[i] + TIMER_SHORT);
                    }
                }
            }
        }
    }
}

// rng's next draw scaled to 0..span - 1 (r x span / 8000h, as the original's LDIV of a positive
// product). A macro, so that a trace build records the draw under the ported function's name.
#define CREW_DRAW(rng, span) ((int16_t)((int32_t)brand_rand(rng) * (span) / RAND_RANGE))

// The ship's speed by its helm (CP_161 C-3; TA-1.0.1.6 AD-3, AD-6): the level is party's
// helmsman's for a ship whose party is nonzero; else a penalty above 1000h carries it (the penalty
// then 0), or rng draws it (5 + r x 6 / 8000h when r x 100 / 8000h is at most 80, else 5 + r x 15
// / 8000h). Helm 0 stops; 1, 3, 5, 7 and 11 give level / 3, 2 and 4 level / 2 (low byte, 0 taken
// as 1); 6 and 13 3 + a draw of 4, 8 2 + one; 9 and 12 5; 10 2; above 13 1 + a draw of 3. The
// penalty's low byte comes off, a negative byte 0.
// Original: SF3 ship_speed_update (CODE_0BC5:345A)
void ship_speed_update(PARTY *party, SHIP *ship, int16_t penalty, BorlandRand *rng)
{
    SJ_TRACE_FN();
    int16_t level;
    if (ship->party != 0u) {
        level = party->position_level[POSITION_HELM];
    } else if (penalty > PENALTY_LEVEL) {
        level = crew_s16(penalty - PENALTY_LEVEL);
        penalty = 0;
    } else if (CREW_DRAW(rng, PERCENT) <= LOW_LEVEL_CHANCE) {
        level = (int16_t)(CREW_DRAW(rng, LEVEL_LOW_SPAN) + LEVEL_BASE);
    } else {
        level = (int16_t)(CREW_DRAW(rng, LEVEL_HIGH_SPAN) + LEVEL_BASE);
    }
    uint8_t speed;
    switch (ship->helm) {
    case 0:
        speed = 0;
        break;
    case 1:
    case 3:
    case 5:
    case 7:
    case 11:
        speed = crew_lo(level / 3);
        if (speed == 0) {
            speed = 1;
        }
        break;
    case 2:
    case 4:
        speed = crew_lo(level / 2);
        if (speed == 0) {
            speed = 1;
        }
        break;
    case 6:
    case 13:
        speed = crew_lo(CREW_DRAW(rng, 4) + 3);
        break;
    case 8:
        speed = crew_lo(CREW_DRAW(rng, 4) + 2);
        break;
    case 9:
    case 12:
        speed = 5;
        break;
    case 10:
        speed = 2;
        break;
    default:
        speed = crew_lo(CREW_DRAW(rng, 3) + 1);
        break;
    }
    speed = crew_lo(speed - crew_lo(penalty));
    if (crew_s8(speed) < 0) {
        speed = 0;
    }
    ship->speed = speed;
}

// ch's hit points after the days' rest: + days (16-bit), at most hp_max (signed).
static void crew_rest(CHARACTER *ch, int16_t days)
{
    memset(ch->conditions, 0, sizeof ch->conditions);
    ch->hp = crew_s16(ch->hp + days);
    if (ch->hp_max < ch->hp) {
        ch->hp = ch->hp_max;
    }
}

// The days' rest (CP_161 C-4, C-7; TA-1.0.1.6 AD-6, AD-8): each of party's officers above -10 hit
// points has his conditions and identify_used cleared and travel_days added (at most hp_max); each
// such record of the crew file the same but identify_used, which the original keeps for the
// sailors; every record written back in place; travel_days 0. GD:RL-4 (AD-8): a crew file that
// cannot be opened (the original read through NULL) is FATAL_PORT, after the officers.
// Original: SF3 crew_heal_travel_days (CODE_09FC:1638)
void crew_heal_travel_days(World *w, PARTY *party)
{
    SJ_TRACE_FN();
    SF3_GAME *game = &w->game;
    for (int i = 0; i < OFFICERS; i++) {
        CHARACTER *ch = &party->crew[i];
        if (ch->hp > HP_DEAD) {
            crew_rest(ch, game->travel_days);
            ch->identify_used = 0;
        }
    }
    FILEOBJ *f = file_open(str_heal_default_crw, str_radar + 4);
    if (f == NULL) {
        proc_fatal(FATAL_PORT, 0, "crew_heal_travel_days");
    }
    CHARACTER rec;
    bool seek_ok = crew_seek(f, CRW_FIRST);
    for (int16_t i = 0; crew_rec_read(f, &rec) && seek_ok; i++) {
        if (rec.hp > HP_DEAD) {
            crew_rest(&rec, game->travel_days);
        }
        crew_seek(f, crew_rec_offset(i));
        crew_rec_write(f, &rec);
        seek_ok = crew_seek(f, crew_rec_offset((int16_t)(i + 1)));
    }
    file_close(f);
    game->travel_days = 0;
}

// [DR-1.0.1 #247] spell itself when g_unlearnable_spells lists it, else 0 (CP_247 F-1): the
// table's bytes, zero-extended, compared with the 16-bit spell up to the terminator, so 0, a
// negative spell and one above 255 give 0. The original's copy of the table to a local has no
// effect. No draw, no global.
// Original: SF3 spell_is_unlearnable (OVL00:0038)
int16_t spell_is_unlearnable(int16_t spell)
{
    SJ_TRACE_FN();
    for (size_t i = 0; g_unlearnable_spells[i] != 0; i++) {
        if ((int16_t)g_unlearnable_spells[i] == spell) {
            return spell;
        }
    }
    return 0;
}

// [DR-1.0.1 #247] A spell level's picks (CP_247 F-2).
enum { MAGE_PICKS = 3 };

// [DR-1.0.1 #247] A mage's new spells at its level (CP_247 F-2, F-5; GD-1.0.1 §13, RL-1): for each
// spell level i below g_spells_per_level[level], up to three picks; a pick draws lo + (hi - lo) x
// r / 8000h from g_mage_spell_ranges[i] on rng, drawn again while spell_is_unlearnable (no pick
// counted), and sets the spell's bit in mage_spellbook when clear, which ends the level; a known
// spell is a failed pick, so three known picks teach nothing. Writes only mage_spellbook; no
// global. TA-1.0.1.8 AD-17 (c): a level of 12 or more, past the table (the original read
// g_con_hp_bonus there), is FATAL_PORT before the read and any draw; char_level_up passes at most
// 11.
// Original: SF3 mage_learn_level_spells (OVL00:0079)
void mage_learn_level_spells(CHARACTER *ch, BorlandRand *rng)
{
    SJ_TRACE_FN();
    if (ch->level >= sizeof g_spells_per_level) {
        proc_fatal(FATAL_PORT, 0, "mage_learn_level_spells");
    }
    for (int16_t i = 0; i < g_spells_per_level[ch->level]; i++) {
        int16_t lo = g_mage_spell_ranges[i * 2];
        int16_t hi = g_mage_spell_ranges[i * 2 + 1];
        bool learned = false;
        int16_t tries = 0;
        do {
            int16_t spell = 0;
            do {
                spell = (int16_t)(CREW_DRAW(rng, hi - lo) + lo);
            } while (spell_is_unlearnable(spell) != 0);
            uint8_t mask = (uint8_t)(1u << (spell % 8));
            if ((ch->mage_spellbook[spell / 8] & mask) == 0) {
                ch->mage_spellbook[spell / 8] = (uint8_t)(ch->mage_spellbook[spell / 8] | mask);
                learned = true;
            }
            tries++;
        } while (tries < MAGE_PICKS && !learned);
    }
}

// One level for ch when its xp has earned it (CP_161 C-5, C-7; TA-1.0.1.6 AD-6, AD-8 (c), (e);
// GD-1.0.1 RL-5): 0 at level 11 (a cleric 10) or when level_for_experience gives no more; else the
// level + 1, the hit dice by class on rng (fighter, paladin, ranger d10 + 1 above CON 16, cleric
// d8, mage d4 then mage_learn_level_spells, thief d6) + g_con_hp_bonus[CON]; with xp for more
// levels the xp cut to the mean of two step sums reaching the new and the next level; xp_copy,
// hp_max, hp_copy, the THAC0; 1. The current hit points stay. GD:RL-4 (AD-8): a class outside the
// six is level_for_experience's FATAL_PORT at the first call (C4 AD-9 (a): the original read a
// stale register there first), the switch's own default FATAL_PORT (unreachable); CON 20 or more,
// read past the table, FATAL_PORT after the die (AD-8 (e)). [DR-1.0.1 #219] mage_learn_level_spells
// takes rng on, the stream char_level_up was given (TA-1.0.1.8 §4.3; CP_219 D-6, closing CP_142
// R-2).
// Original: SF3 char_level_up (OVL00:0168)
int16_t char_level_up(CHARACTER *ch, BorlandRand *rng)
{
    SJ_TRACE_FN();
    if (ch->level > LEVEL_CAP || (ch->level > CLERIC_LEVEL_CAP && ch->class_bits == CLASS_CLERIC)) {
        return 0;
    }
    if (level_for_experience(ch->class_bits, ch->xp) <= ch->level) {
        return 0;
    }
    ch->level++;
    DICE die = {0, 1, 0};
    switch (ch->class_bits) {
    case 0:
    case CLASS_FIGHTER:
    case CLASS_PALADIN:
    case CLASS_RANGER:
        die.sides = SIDES_FIGHTER;
        break;
    case CLASS_CLERIC:
        die.sides = SIDES_CLERIC;
        break;
    case CLASS_MAGE:
        die.sides = SIDES_MAGE;
        break;
    case CLASS_THIEF:
        die.sides = SIDES_THIEF;
        break;
    default:
        proc_fatal(FATAL_PORT, 0, "char_level_up");
    }
    int16_t roll = dice_roll(rng, &die);
    uint8_t con = ch->abilities[CON_INDEX];
    if (con >= sizeof g_con_hp_bonus) {
        proc_fatal(FATAL_PORT, 0, "char_level_up");
    }
    int16_t gain = crew_s16(roll + g_con_hp_bonus[con]);
    if (die.sides == SIDES_FIGHTER && con > CON_EXTRA_ABOVE) {
        gain = crew_s16(gain + 1);
    } else if (ch->class_bits == CLASS_MAGE) {
        // [DR-1.0.1 #219]
        mage_learn_level_spells(ch, rng);
    }
    if (ch->level < level_for_experience(ch->class_bits, ch->xp)) {
        // The first sums of 500 + r x 500 / 8000h steps whose levels reach the new level and the
        // next.
        int32_t sum1 = 0;
        while (level_for_experience(ch->class_bits, sum1) < ch->level) {
            sum1 = crew_add32(sum1, CREW_DRAW(rng, XP_STEP) + XP_STEP);
        }
        int32_t sum2 = 0;
        while (level_for_experience(ch->class_bits, sum2) < ch->level + 1) {
            sum2 = crew_add32(sum2, CREW_DRAW(rng, XP_STEP) + XP_STEP);
        }
        ch->xp = crew_add32(sum1, sum2) / 2;
    }
    if (ch->xp_copy < ch->xp) {
        ch->xp_copy = ch->xp;
    }
    ch->hp_max = crew_s16(ch->hp_max + gain);
    if (ch->hp_copy < ch->hp_max) {
        ch->hp_copy = ch->hp_max;
    }
    char_update_thac0(ch);
    return 1;
}

// The levels on docking (CP_161 C-6, C-7; TA-1.0.1.6 §12 seam 3, AD-8): each living sailor of the
// crew file gets char_level_up on g_rand, every record written back in place; xp / 100 of each
// who rose goes to a pool and "%d CREW GAIN A LEVEL." shows when any did; the captain gets pool /
// 2, officers 1-9 pool / 4; each officer takes his hit points from game.crew_hp and a living one
// gets char_level_up, with "%s, YOU GAIN A LEVEL!" for the captain and "%s, GAINS A LEVEL!" for
// another (the name copied NUL-ended); DEFAULT.PTY written. A level gained does not reach the
// bridge positions (GD-1.0.1 RL-1, §13). GD:RL-4 (AD-8): a crew file that cannot be opened (the
// original read through NULL) is FATAL_PORT.
// Original: SF3 crew_advance_levels (OVL00:046A)
void crew_advance_levels(void)
{
    SJ_TRACE_FN();
    int32_t pool = 0;
    FILEOBJ *f = file_open(str_levelup_default_crw, str_levelup_mode_r);
    if (f == NULL) {
        proc_fatal(FATAL_PORT, 0, "crew_advance_levels");
    }
    CHARACTER rec;
    int16_t risen = 0;
    bool seek_ok = crew_seek(f, CRW_FIRST);
    for (int16_t i = 0; crew_rec_read(f, &rec) && seek_ok; i++) {
        if (rec.hp > 0 && char_level_up(&rec, &g_rand) != 0) {
            pool = crew_add32(pool, rec.xp / POOL_DIVISOR);
            risen = crew_s16(risen + 1);
        }
        crew_seek(f, crew_rec_offset(i));
        crew_rec_write(f, &rec);
        seek_ok = crew_seek(f, crew_rec_offset((int16_t)(i + 1)));
    }
    file_close(f);
    if (risen != 0) {
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_crew_gain_level_fmt, risen);
        gui_message_box(g_sprintf_buf, COLOR_BOX, 0, 0);
    }
    g_party.crew[0].xp = crew_add32(g_party.crew[0].xp, pool / 2);
    pool /= 4;
    for (int i = 1; i < OFFICERS; i++) {
        g_party.crew[i].xp = crew_add32(g_party.crew[i].xp, pool);
    }
    for (int i = 0; i < OFFICERS; i++) {
        CHARACTER *ch = &g_party.crew[i];
        ch->hp = g_world.game.crew_hp[i];
        if (ch->hp > 0 && char_level_up(ch, &g_rand) != 0) {
            char name[NAME_SIZE + 1];
            memcpy(name, ch->name, NAME_SIZE);
            name[NAME_SIZE] = '\0';
            snprintf(g_sprintf_buf, sizeof g_sprintf_buf,
                     i == 0 ? str_you_gain_level_fmt : str_gains_level_fmt, name);
            gui_message_box(g_sprintf_buf, COLOR_BOX, 0, 0);
        }
    }
    party_write(&g_party, str_levelup_default_pty);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
