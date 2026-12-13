// [DR-1.0.1 #313] game/deck's OVL21 (TA-1.0.1.10 §4.1, §4.2, §4.7, §4.11, AD-4, AD-12; GD-1.0.1
// RL-1, RL-5, PD-30, PD-31, §13; coding plan CP_313 D-1, D-3, D-8 to D-10): the strength bonuses,
// the level drain and the hit and damage roll, str_damage_bonus, str_hit_bonus, char_level_drain
// and attack_resolve (SJ_decomp src/otc/OVL21.c; docs/game/otc-attacks.md "The hit and damage
// roll: attack_resolve (P5.67)", "Globals, quirks and evidence of the hit roll (P5.67)"), as the
// original in its order, with the tables and strings they read. Each table is OTC's own copy,
// distinct from C4's and SF3's.
#include "game/deck/deck.h"
#include "deck_internal.h"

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

// [DR-1.0.1 #313] snprintf, memchr and memcpy are bounded here; the analyzer asks for Annex K's _s
// forms, which are not portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// [DR-1.0.1 #313] The original's constants (CP_313 C-2, D-1): the abilities' places, the classes,
// races and their weapons' ids, the conditions, the target's bits (foe_bits, creature_bits,
// resistance, immunity) and the weapon's (use, traits), the attack slot's flags, the messages'
// colours, the level drain's limits and steps.
enum {
    AB_STR = 0,
    AB_CON = 3,
    AB_DEX = 5,
    STR_MAX = 25,
    CON_MAX = 20,
    DEX_TOP = 18,
    CLASS_ANY = 0x00,
    CLASS_CLERIC = 0x01,
    CLASS_FIGHTER = 0x04,
    CLASS_PALADIN = 0x08,
    CLASS_RANGER = 0x10,
    CLASS_MAGE = 0x20,
    CLASS_THIEF = 0x40,
    RACE_ELF = 1,
    RACE_GNOME = 3,
    RACE_HALFLING = 4,
    RACE_DWARF = 5,
    ID_ELF_BOW = 0xC2,
    ID_SLING_A = 0x13,
    ID_SLING_B = 0x19,
    ID_SLING_C = 0x1F,
    ID_SLING_D = 0x20,
    ID_SLING_LOW = 0x62,
    ID_SLING_HIGH = 0x68,
    EXC_STR_1 = 1,
    EXC_STR_51 = 51,
    EXC_STR_76 = 76,
    EXC_STR_91 = 91,
    EXC_STR_100 = 100,
    COND_BLINDED = 0x01,
    COND_INVISIBLE = 0x06,
    COND_AFRAID = 0x08,
    COND_ARMOUR = 0x09,
    COND_BLESS = 0x0B,
    COND_BLUR = 0x0C,
    COND_CURSE = 0x0E,
    COND_BESTOW_CURSE = 0x0F,
    COND_ENLARGED = 0x16,
    COND_FIRE_SHIELD_A = 0x19,
    COND_FIRE_SHIELD_B = 0x1A,
    COND_PARALYZED = 0x22,
    COND_PRAYER_OTHER = 0x24,
    COND_MISSILE_SHIELD = 0x25,
    COND_PROT_EVIL = 0x26,
    COND_VAMPIRIC = 0x27,
    COND_PROT_GOOD = 0x28,
    COND_PRAYER = 0x29,
    COND_REDUCED = 0x2A,
    COND_SLOWED = 0x30,
    COND_AID = 0x33,
    COND_STONESKIN = 0x35,
    COND_CHILL = 0x38,
    COND_MIRROR = 0x3B,
    COND_SHOCKING = 0x3E,
    FOE_RANGER = 0x10,
    FOE_DWARF = 0x100,
    FOE_GNOME = 0x400,
    FOE_HIT = 0x800,
    CREATURE_UNDEAD = 0x200,
    RESIST_UNMAGICAL_A = 0x02,
    RESIST_UNMAGICAL_B = 0x04,
    RESIST_HALF = 0x20,
    RESIST_DOUBLE = 0x40,
    RESIST_HALF_ALL = 0x80,
    IMMUNE_HIT = 0x02,
    IMMUNE_UNMAGICAL = 0x1000,
    IMMUNE_MAGICAL = 0x2000,
    ALIGN_EVIL = 0x40,
    ALIGN_GOOD = 0x10,
    USE_MISSILE = 0x01,
    TRAIT_MAGICAL = 0x10,
    THIEF_BACKSTAB_RANGE = 2,
    SLOT_PARALYZE = 0x40,
    SLOT_DRAIN_1 = 0x100,
    SLOT_DRAIN_2 = 0x200,
    SLOT_SLOW = 0x200,
    SLOT_STR_DRAIN = 0x20,
    ATTACK_SLOTS = 3,
    COLOR_DRAIN = 0x0E,
    COLOR_MESSAGE = 0x0F,
    COLOR_SLOWED = 4,
    HP_DEAD = -11,
    HP_SLAIN = -10,
    HP_MAX_MIN = 2,
    LEVEL_TOP = 12,
    XP_STEP = 500,
    SPELLS_MAGE = 69,
    SPELLS_CLERIC = 37,
    PALADIN_SPELL_LEVEL = 4,
    PARALYSIS_ROUNDS = 99,
    VAMPIRIC_DICE_MAX = 12
};

// [DR-1.0.1 #313] OTC DGROUP 1ED6, 1EF0, 1F0A, 1F1F (OTC.bin; CP_313 C-3, D-8): the STR damage and
// hit adjustments (STR 0-25), the CON hit-point adjustment (CON 0-20) and the DEX missile hit
// adjustment (DEX 0-18).
static const int8_t g_str_damage_adjust[26] = {-1, -1, -1, -1, -1, -1, 0, 0, 0, 0, 0, 0, 0,
                                               0,  0,  0,  1,  1,  2,  7, 8, 9, 9, 9, 9, 10};
static const int8_t g_str_hit_adjust[26] = {-3, -3, -3, -3, -2, -2, -1, -1, 0, 0, 0, 0, 0,
                                            0,  0,  0,  0,  1,  1,  4,  5,  6, 7, 8, 9, 10};
static const int8_t g_con_hp_adjust[21] = {0, -3, -2, -2, -1, -1, -1, 0, 0, 0, 0,
                                           0, 0,  0,  0,  1,  2,  2,  2, 2, 2};
static const int8_t g_dex_missile_hit_adjust[19] = {0, -6, -4, -3, -2, -1, 0, 0, 0, 0,
                                                    0, 0,  0,  0,  0,  1,  2, 2, 3};
_Static_assert(sizeof g_str_damage_adjust == 26, "CP_313 C-3: g_str_damage_adjust has 26 entries");
_Static_assert(sizeof g_str_hit_adjust == 26, "CP_313 C-3: g_str_hit_adjust has 26 entries");
_Static_assert(sizeof g_con_hp_adjust == 21, "CP_313 C-3: g_con_hp_adjust has 21 entries");
_Static_assert(sizeof g_dex_missile_hit_adjust == 19,
               "CP_313 C-3: g_dex_missile_hit_adjust has 19 entries");

// [DR-1.0.1 #313] OTC DGROUP 07DA, 0851 (OTC.bin; CP_313 C-3): the highest spell level of a mage
// and of a cleric by level 1-11; and DGROUP 08C8, 08D2, each spell level's first and end index
// into mage_memorized and cleric_memorized, read at the highest level's place. The byte before
// each of the first two (07D9, 0850) is 0, which a level of 0 reads (CP_313 C-4).
static const uint8_t g_mage_max_spell_level[11] = {1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 5};
static const uint8_t g_cleric_max_spell_level[11] = {1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6};
static const uint8_t g_mage_spell_ranges[10] = {0, 19, 19, 35, 35, 50, 50, 63, 63, 69};
static const uint8_t g_cleric_spell_ranges[10] = {0, 7, 7, 15, 15, 24, 24, 31, 31, 37};
_Static_assert(sizeof g_mage_max_spell_level == 11, "CP_313 C-3: 11 mage levels");
_Static_assert(sizeof g_cleric_max_spell_level == 11, "CP_313 C-3: 11 cleric levels");
_Static_assert(sizeof g_mage_spell_ranges == 10, "CP_313 C-3: 10 mage range bytes");
_Static_assert(sizeof g_cleric_spell_ranges == 10, "CP_313 C-3: 10 cleric range bytes");

// [DR-1.0.1 #313] OTC DGROUP 1F32-200F: the drain's, the hit's and the slot's messages
// (OTC.bin). The four constants combat_message takes are writable, as the original's DGROUP:
// combat_message's split would cut them in place (CP_313 C-5; CP_309 D-8; CP_306 R-7).
static const char str_level_drain_fmt[] = "%s LOSES %d LEVELS!";                /* 1F32 */
static char str_shocking_grasp_goes_off[] = "THE SHOCKING GRASP GOES OFF.";     /* 1F46 */
static char str_stoneskin_repels[] = "STONE SKIN REPELLS THE ATTACK";           /* 1F63 */
static const char str_paralyzed_fmt[] = "%s IS PARALYZED.";                     /* 1F81 */
static const char str_feels_weaker_fmt[] = "%s FEELS WEAKER.";                  /* 1F92 */
static const char str_fades_away_fmt[] = "%s FADES AWAY.";                      /* 1FA3 */
static const char str_is_slowed_fmt[] = "%s IS SLOWED";                         /* 1FB2 */
static char str_vampiric_touch_used[] = "VAMPIRIC TOUCH IS USED.";              /* 1FBF */
static char str_mirror_image_hit[] = "A MIRROR IMMAGE IS HIT.";                 /* 1FD7 */
static const char str_damage_bounces_fmt[] = "%s, %d DAMAGE BOUNCES INTO YOU!"; /* 1FEF */
static const char str_backstabbed[] = "BACKSTABBED";                            /* 200F */

// ------------------------------------------------------------------------------ helpers

// [DR-1.0.1 #313] The original's 16-bit word of v, read as signed (otc_items.c's items_s16, copied:
// CP_310 D-2's precedent; CP_313 D-3).
static int16_t hit_s16(int32_t v)
{
    uint16_t u = (uint16_t)((uint32_t)v & 0xFFFFu);
    return u < 0x8000u ? (int16_t)u : (int16_t)((int32_t)u - 0x10000);
}

// [DR-1.0.1 #313] The original's 8-bit byte of v, read as signed (the blows' count, ITEM.attacks).
static int8_t hit_s8(int32_t v)
{
    uint8_t u = (uint8_t)((uint32_t)v & 0xFFu);
    return u < 0x80u ? (int8_t)u : (int8_t)((int32_t)u - 0x100);
}

// [DR-1.0.1 #313] TA-1.0.1.10 AD-12 (c) (CP_306 D-7's rule; CP_313 C-4, D-3): name when it holds a
// NUL in its 26 bytes, else proc_fatal(FATAL_PORT, 0, fn) before a format reads past the field.
// Port-only, untraced.
static const char *hit_name(const CHARACTER *c, const char *fn)
{
    if (memchr(c->name, '\0', sizeof c->name) == NULL) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    return c->name;
}

// [DR-1.0.1 #313] c's CON adjustment, CON above 20 proc_fatal(FATAL_PORT, 0, "char_level_drain")
// before the read (AD-12 (c); CP_313 C-4). Port-only, untraced.
static int16_t con_adjust(const CHARACTER *c)
{
    if (c->abilities[AB_CON] > CON_MAX) {
        proc_fatal(FATAL_PORT, 0, "char_level_drain");
    }
    return g_con_hp_adjust[c->abilities[AB_CON]];
}

// [DR-1.0.1 #313] c's STR, above 25 proc_fatal(FATAL_PORT, 0, fn) before a table's read (AD-12 (c);
// CP_313 C-4). Port-only, untraced.
static uint8_t str_index(const CHARACTER *c, const char *fn)
{
    if (c->abilities[AB_STR] > STR_MAX) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    return c->abilities[AB_STR];
}

// [DR-1.0.1 #313] A warrior's exceptional strength counts: class_bits exactly 4, 8 or 10h,
// whatever the STR (GD-1.0.1 §13 line 526).
static bool str_exceptional(const CHARACTER *c)
{
    return c->class_bits == CLASS_FIGHTER || c->class_bits == CLASS_PALADIN ||
           c->class_bits == CLASS_RANGER;
}

// ------------------------------------------------------------------------------ the bonuses

// [DR-1.0.1 #313] The STR damage adjustment (CP_313 C-2, C-3): g_str_damage_adjust[STR], and for
// a warrior (str_exceptional) + 4 at exc_str 100 or more, + 3 at 91, + 2 at 76, + 1 at 1. STR above
// 25 is proc_fatal(FATAL_PORT, 0, "str_damage_bonus") (AD-12 (c)). Original: OTC str_damage_bonus
// (OVL21:0000)
int16_t str_damage_bonus(CHARACTER *c)
{
    SJ_TRACE_FN();
    int16_t b = g_str_damage_adjust[str_index(c, "str_damage_bonus")];
    if (str_exceptional(c)) {
        uint8_t e = c->exc_str[0];
        if (e >= EXC_STR_100) {
            b = (int16_t)(b + 4);
        } else if (e >= EXC_STR_91) {
            b = (int16_t)(b + 3);
        } else if (e >= EXC_STR_76) {
            b = (int16_t)(b + 2);
        } else if (e >= EXC_STR_1) {
            b = (int16_t)(b + 1);
        }
    }
    return b;
}

// [DR-1.0.1 #313] The STR to-hit adjustment (CP_313 C-2, C-3): g_str_hit_adjust[STR], and for a
// warrior + 2 at exc_str 100 or more, + 1 at 51. STR above 25 is proc_fatal(FATAL_PORT, 0,
// "str_hit_bonus") (AD-12 (c)). Original: OTC str_hit_bonus (OVL21:0077)
int16_t str_hit_bonus(CHARACTER *c)
{
    SJ_TRACE_FN();
    int16_t b = g_str_hit_adjust[str_index(c, "str_hit_bonus")];
    if (str_exceptional(c)) {
        uint8_t e = c->exc_str[0];
        if (e >= EXC_STR_100) {
            b = (int16_t)(b + 2);
        } else if (e >= EXC_STR_51) {
            b = (int16_t)(b + 1);
        }
    }
    return b;
}

// ------------------------------------------------------------------------------ the level drain

// [DR-1.0.1 #313] One random sum of steps (rand x 500 / 8000h) + 500 from 0 while
// level_for_experience of c's class stays below level (CP_313 C-2, D-9).
static int32_t drain_sum(const CHARACTER *c, int16_t level)
{
    int32_t sum = 0;
    while (level_for_experience(c->class_bits, sum) < level) {
        int16_t r = brand_rand(&g_rand);
        sum += (int32_t)hit_s16((int32_t)r * XP_STEP / 0x8000) + XP_STEP;
    }
    return sum;
}

// [DR-1.0.1 #313] levels hit-point rolls of {sides, 1, 0} plus c's CON adjustment off hp_max, each
// rerolled while below floor (0: none); a warrior's CON above 16 takes CON - 16 more per level.
static void drain_hp(CHARACTER *c, int16_t levels, uint8_t sides, int16_t floor, bool warrior)
{
    DICE die = {sides, 1, 0};
    for (int16_t i = 0; i < levels; i++) {
        int16_t v;
        do {
            v = hit_s16((int32_t)dice_roll(&g_rand, &die) + con_adjust(c));
        } while (floor != 0 && v < floor);
        c->hp_max = hit_s16((int32_t)c->hp_max - v);
        if (warrior && c->abilities[AB_CON] > 16) {
            c->hp_max = hit_s16((int32_t)c->hp_max - (c->abilities[AB_CON] - 16));
        }
    }
}

// [DR-1.0.1 #313] The first forgotten index of a class's spells: ranges[max_level[level - 1]],
// a level of 0 reading the byte before max_level, which is 0 (CP_313 C-4's RL-5 value: every
// spell forgotten).
static uint8_t drain_spell_from(const uint8_t *max_level, const uint8_t *ranges, int16_t level)
{
    if (level == 0) {
        return ranges[0]; // DGROUP 07D9 / 0850: the byte before the table, 0
    }
    return ranges[max_level[level - 1]];
}

// [DR-1.0.1 #313] Level drain (CP_313 C-2, D-9; GD-1.0.1 PD-30, §13 line 524): more levels than c
// has: level 0, hp and hp_copy -11. Else "%s LOSES %d LEVELS!" (0Eh), level - levels (8-bit), xp
// the mean of two drain_sums, to the new level and the next; hp_max loses one roll per level by
// class: 0, 4, 8 and 10h d10 rerolled below 4 with CON above 16 taking CON - 16 more (10h's die
// sides, unset in the original, are 10: GD-1.0.1 PD-30); 1 d8 below 3; 20h d4, no reroll; 40h d6
// below 2; other classes none. A paladin forgets cleric_memorized from
// ranges[max[level - 4]] at level 4 or more and all below; a cleric from ranges[max[level - 1]];
// a mage mage_memorized from its tables (the original's index takes one spell level too many,
// kept). hp_max at least 2, and hp = hp_max. CON above 20, a new level of 12 or more (whose second
// sum never ends) and a name with no NUL are proc_fatal(FATAL_PORT, 0, "char_level_drain") (AD-12
// (c), (e)). Original: OTC char_level_drain (OVL21:00CE)
void char_level_drain(CHARACTER *c, int16_t levels)
{
    SJ_TRACE_FN();
    const char *fn = "char_level_drain";
    if ((int16_t)c->level < levels) {
        c->level = 0;
        c->hp = HP_DEAD;
        c->hp_copy = HP_DEAD;
        return;
    }
    uint8_t level = (uint8_t)((uint32_t)c->level - (uint32_t)levels);
    if (level >= LEVEL_TOP) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_level_drain_fmt, hit_name(c, fn),
             (int)levels);
    combat_message(g_sprintf_buf, COLOR_DRAIN);
    c->level = level;
    int32_t sum1 = drain_sum(c, level);
    int32_t sum2 = drain_sum(c, (int16_t)(level + 1));
    c->xp = (sum1 + sum2) / 2;
    switch (c->class_bits) {
    case CLASS_PALADIN:
        drain_hp(c, levels, 10, 4, true);
        for (uint8_t i = level < PALADIN_SPELL_LEVEL
                             ? 0
                             : g_cleric_spell_ranges[g_cleric_max_spell_level[level - 4]];
             i < SPELLS_CLERIC; i++) {
            c->cleric_memorized[i] = 0;
        }
        break;
    case CLASS_ANY:
    case CLASS_FIGHTER:
    case CLASS_RANGER: // GD-1.0.1 PD-30: the ranger's sides, unset in the original, are a d10
        drain_hp(c, levels, 10, 4, true);
        break;
    case CLASS_CLERIC:
        drain_hp(c, levels, 8, 3, false);
        for (uint8_t i = drain_spell_from(g_cleric_max_spell_level, g_cleric_spell_ranges, level);
             i < SPELLS_CLERIC; i++) {
            c->cleric_memorized[i] = 0;
        }
        break;
    case CLASS_MAGE:
        drain_hp(c, levels, 4, 0, false);
        for (uint8_t i = drain_spell_from(g_mage_max_spell_level, g_mage_spell_ranges, level);
             i < SPELLS_MAGE; i++) {
            c->mage_memorized[i] = 0;
        }
        break;
    case CLASS_THIEF:
        drain_hp(c, levels, 6, 2, false);
        break;
    default:
        break;
    }
    if (c->hp_max < HP_MAX_MIN) {
        c->hp_max = HP_MAX_MIN;
    }
    c->hp = c->hp_max;
}

// ------------------------------------------------------------------------------ the hit roll

// [DR-1.0.1 #313] One blow's needs, the original's locals that the damage reads too.
typedef struct BlowNeed {
    uint16_t plus;    // local_12: hit_bonus, + slayer_bonus; taken off the need
    uint16_t bonus;   // local_e: hit_bonus, + slayer_bonus; added to the damage with STR's
    uint8_t disabled; // local_c: the target's first disabling condition, or 0
} BlowNeed;

// [DR-1.0.1 #313] The number a blow needs (CP_313 C-2, D-10; GD-1.0.1 PD-31, §13 lines 520-521):
// THAC0 + the target's ac_bonus - 10 - hit_bonus - (missile: the DEX entry, DEX above 18 the
// DEX-18 one; melee: str_hit_bonus); backstab -4; the racial weapons and foes -1 each; a disabled
// target 1 (melee) or -4 (missile); the attacker's conditions 0Bh, 29h -1, 24h +1, 1 +4, 0Eh +1,
// 0Fh +2; the target's 26h (or a paladin) against alignment 40h -2, 28h against 10h -2, 0Ch +3, 6
// +4, a missile against 25h with no hit_bonus 21; a fitting slayer - slayer_bonus; an unaffected
// target 99 (r's unaffected + 1); immunity 2 +4; less plus; at least 1. Untraced.
static int16_t need_roll(CHARACTER *a, CHARACTER *t, const ITEM *w, bool backstab, BlowNeed *b,
                         ATTACK_RESULT *r)
{
    bool missile = (w->use & USE_MISSILE) != 0;
    int32_t adj;
    if (!missile) {
        adj = str_hit_bonus(a);
    } else {
        uint8_t dex = a->abilities[AB_DEX];
        adj = g_dex_missile_hit_adjust[dex > DEX_TOP ? DEX_TOP : dex]; // GD-1.0.1 PD-31
    }
    int32_t n = (int32_t)a->thac0 + t->ac_bonus - 10 - w->hit_bonus - adj;
    b->plus = w->hit_bonus;
    b->bonus = w->hit_bonus;
    if (backstab) {
        n -= 4;
    }
    if (a->race == RACE_ELF && w->id == ID_ELF_BOW) {
        n--;
    }
    if (a->race == RACE_HALFLING &&
        (w->id == ID_SLING_A || w->id == ID_SLING_B || w->id == ID_SLING_C || w->id == ID_SLING_D ||
         (w->id > ID_SLING_LOW && w->id < ID_SLING_HIGH))) {
        n--;
    }
    if (a->class_bits == CLASS_RANGER && (t->foe_bits & FOE_RANGER) != 0) {
        n--;
    }
    if (a->race == RACE_DWARF && (t->foe_bits & FOE_DWARF) != 0) {
        n--;
    }
    if (a->race == RACE_GNOME && (t->foe_bits & FOE_GNOME) != 0) {
        n--;
    }
    b->disabled = 0;
    for (size_t i = 0; g_disabling_conditions[i] != 0; i++) {
        if (char_has_condition(t, g_disabling_conditions[i]) != 0) {
            b->disabled = g_disabling_conditions[i];
            break;
        }
    }
    if (b->disabled != 0) {
        n = missile ? n - 4 : 1;
    }
    n -= char_has_condition(a, COND_BLESS) != 0 ? 1 : 0;
    n -= char_has_condition(a, COND_PRAYER) != 0 ? 1 : 0;
    n += char_has_condition(a, COND_PRAYER_OTHER) != 0 ? 1 : 0;
    n += char_has_condition(a, COND_BLINDED) != 0 ? 4 : 0;
    n += char_has_condition(a, COND_CURSE) != 0 ? 1 : 0;
    n += char_has_condition(a, COND_BESTOW_CURSE) != 0 ? 2 : 0;
    if ((char_has_condition(t, COND_PROT_EVIL) != 0 || a->class_bits == CLASS_PALADIN) &&
        (a->alignment & ALIGN_EVIL) != 0) {
        n -= 2;
    }
    if (char_has_condition(t, COND_PROT_GOOD) != 0 && (a->alignment & ALIGN_GOOD) != 0) {
        n -= 2;
    }
    n += char_has_condition(t, COND_BLUR) != 0 ? 3 : 0;
    n += char_has_condition(t, COND_INVISIBLE) != 0 ? 4 : 0;
    if (missile && char_has_condition(t, COND_MISSILE_SHIELD) != 0 && w->hit_bonus == 0) {
        n = 21;
    }
    if (w->slayer_bonus != 0 && (w->slayer_mask & t->creature_bits) == w->slayer_mask) {
        n -= w->slayer_bonus;
        b->plus = (uint16_t)(b->plus + w->slayer_bonus);
        b->bonus = (uint16_t)(b->bonus + w->slayer_bonus);
    }
    if ((b->plus == 0 && (t->resistance & (RESIST_UNMAGICAL_A | RESIST_UNMAGICAL_B)) != 0) ||
        hit_s16(b->plus) < (int16_t)t->hit_plus_needed) {
        n = 99;
        if (r != NULL) {
            r->unaffected = hit_s16((int32_t)r->unaffected + 1);
        }
    }
    if ((t->immunity & IMMUNE_HIT) != 0) {
        n += 4;
    }
    int16_t need = hit_s16(n - b->plus);
    return need < 1 ? 1 : need;
}

// [DR-1.0.1 #313] A hit's damage before the slot (CP_313 C-2, D-10; GD-1.0.1 §13 lines 520, 523):
// the weapon's dice (damage_sm for a small target); the attacker's 16h + d / 2, 2Ah - d / 2, 3Eh
// "THE SHOCKING GRASP GOES OFF." and 1d8 + level (3Eh kept); a backstab x (level / 4 + 1); bonus +
// str_damage_bonus added; the target's resistances and immunities; its STONE SKIN (35h) 0, ticked,
// "STONE SKIN REPELLS THE ATTACK". Untraced.
static int16_t damage_roll(CHARACTER *a, CHARACTER *t, const ITEM *w, bool backstab, BlowNeed *b)
{
    int16_t d = dice_roll(&g_rand, t->small == 0 ? &w->damage_l : &w->damage_sm);
    if (char_has_condition(a, COND_ENLARGED) != 0) {
        d = hit_s16((int32_t)d + d / 2);
    }
    if (char_has_condition(a, COND_REDUCED) != 0) {
        d = hit_s16((int32_t)d - d / 2);
    }
    if (char_has_condition(a, COND_SHOCKING) != 0) {
        combat_message(str_shocking_grasp_goes_off, COLOR_MESSAGE);
        DICE grasp = {8, 1, a->level};
        d = hit_s16((int32_t)d + dice_roll(&g_rand, &grasp));
    }
    if (backstab) {
        d = hit_s16((int32_t)d * (a->level / 4 + 1));
    }
    b->bonus = (uint16_t)(b->bonus + (uint16_t)str_damage_bonus(a));
    d = hit_s16((int32_t)d + b->bonus);
    bool magical = (w->traits & TRAIT_MAGICAL) != 0;
    if ((t->resistance & RESIST_HALF) != 0 && !magical) {
        d = (int16_t)(d / 2);
    }
    if ((t->immunity & IMMUNE_UNMAGICAL) != 0 && !magical) {
        d = 0;
    }
    if ((t->immunity & IMMUNE_MAGICAL) != 0 && magical) {
        d = 0;
    }
    if ((t->resistance & RESIST_HALF_ALL) != 0) {
        d = (int16_t)(d / 2);
    }
    if ((t->resistance & RESIST_DOUBLE) != 0 && !magical) {
        d = hit_s16((int32_t)d * 2);
    }
    if (char_has_condition(t, COND_STONESKIN) != 0) {
        d = 0;
        char_condition_tick(t, COND_STONESKIN);
        combat_message(str_stoneskin_repels, COLOR_MESSAGE);
    }
    return d;
}

// [DR-1.0.1 #313] The attacker's slot on a hit (CP_313 C-2, C-6): flags_a 40h a paralysis save
// (char_save_number(target, 0, 7, 9) and a draw; below it 22h for 99 rounds and "%s IS
// PARALYZED."); flags_c 20h with STR above 0 STR - 1, at 0 "%s FADES AWAY." and hp -11, else "%s
// FEELS WEAKER."; flags_a 100h one level drained, 200h two; flags_b 200h slowed (30h) and "%s IS
// SLOWED" (4). Untraced.
static void slot_effects(const ATTACK *slot, CHARACTER *t, const char *fn)
{
    if ((slot->flags_a & SLOT_PARALYZE) != 0) {
        int16_t save = char_save_number(t, 0, 7, 9);
        int16_t roll = hit_s16((int32_t)brand_rand(&g_rand) * 20 / 0x8000);
        if (roll < save) {
            char_condition_add(t, COND_PARALYZED, PARALYSIS_ROUNDS);
            snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_paralyzed_fmt, hit_name(t, fn));
            combat_message(g_sprintf_buf, COLOR_MESSAGE);
        }
    }
    if ((slot->flags_c & SLOT_STR_DRAIN) != 0 && t->abilities[AB_STR] != 0) {
        t->abilities[AB_STR] = (uint8_t)(t->abilities[AB_STR] - 1);
        if (t->abilities[AB_STR] == 0) {
            snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_fades_away_fmt, hit_name(t, fn));
            combat_message(g_sprintf_buf, COLOR_MESSAGE);
            t->hp = HP_DEAD;
        } else {
            snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_feels_weaker_fmt, hit_name(t, fn));
            combat_message(g_sprintf_buf, COLOR_MESSAGE);
        }
    }
    if ((slot->flags_a & SLOT_DRAIN_1) != 0) {
        char_level_drain(t, 1);
    }
    if ((slot->flags_a & SLOT_DRAIN_2) != 0) {
        char_level_drain(t, 2);
    }
    if ((slot->flags_b & SLOT_SLOW) != 0) {
        char_condition_add(t, COND_SLOWED, 0);
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_is_slowed_fmt, hit_name(t, fn));
        combat_message(g_sprintf_buf, COLOR_SLOWED);
    }
}

// [DR-1.0.1 #313] The attacker's and the target's conditions after the slot (CP_313 C-2, C-6;
// GD-1.0.1 §13 line 525): VAMPIRIC TOUCH (attacker 27h) on a living target d + 6s of min(level,
// 12), the attacker healed by them past hp_max, "VAMPIRIC TOUCH IS USED.", 27h cleared either way;
// MIRROR IMAGE (target 3Bh) a draw over its duration, the last image d 0, ticked, "A MIRROR IMMAGE
// IS HIT."; CHILL TOUCH (attacker 38h) a living target d + 1d4 + 1, an undead a save
// (char_save_number(target, 4, 6, 1) and a draw; below it a dropped 1d4 and 8 for round + 1); a
// fire shield (target 19h or 1Ah) d on the attacker, foe_bits 800h, "%s, %d DAMAGE BOUNCES INTO
// YOU!"; ARMOUR (target 9) ticked d times when d is below its duration, else cleared. Returns d.
// Untraced.
static int16_t condition_effects(CHARACTER *a, CHARACTER *t, int16_t d, const char *fn)
{
    if (char_has_condition(a, COND_VAMPIRIC) != 0) {
        if ((t->creature_bits & CREATURE_UNDEAD) == 0) {
            DICE touch = {6, a->level < VAMPIRIC_DICE_MAX + 1 ? a->level : VAMPIRIC_DICE_MAX, 0};
            int16_t v = dice_roll(&g_rand, &touch);
            d = hit_s16((int32_t)d + v);
            a->hp = hit_s16((int32_t)a->hp + v);
            combat_message(str_vampiric_touch_used, COLOR_MESSAGE);
        }
        char_condition_clear(a, COND_VAMPIRIC);
    }
    if (char_has_condition(t, COND_MIRROR) != 0) {
        int16_t dur = char_condition_duration(t, COND_MIRROR);
        int16_t pick = hit_s16((int32_t)dur * brand_rand(&g_rand) / 0x8000);
        if (pick == hit_s16((int32_t)dur - 1)) {
            d = 0;
            char_condition_tick(t, COND_MIRROR);
            combat_message(str_mirror_image_hit, COLOR_MESSAGE);
        }
    }
    if (char_has_condition(a, COND_CHILL) != 0) {
        DICE chill = {4, 1, 0};
        if ((t->creature_bits & CREATURE_UNDEAD) == 0) {
            chill.bonus = 1;
            d = hit_s16((int32_t)d + dice_roll(&g_rand, &chill));
        } else {
            int16_t save = char_save_number(t, 4, 6, 1);
            int16_t roll = hit_s16((int32_t)brand_rand(&g_rand) * 20 / 0x8000);
            if (roll < save) {
                (void)dice_roll(&g_rand, &chill);
                char_condition_add(t, COND_AFRAID, (uint8_t)((uint32_t)g_otc.round + 1));
            }
        }
    }
    if (char_has_condition(t, COND_FIRE_SHIELD_A) != 0 ||
        char_has_condition(t, COND_FIRE_SHIELD_B) != 0) {
        a->hp = hit_s16((int32_t)a->hp - d);
        a->foe_bits |= FOE_HIT;
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_damage_bounces_fmt, hit_name(a, fn),
                 (int)d);
        combat_message(g_sprintf_buf, COLOR_MESSAGE);
    }
    if (char_has_condition(t, COND_ARMOUR) != 0) {
        int16_t dur = char_condition_duration(t, COND_ARMOUR);
        if (d < dur) {
            for (int16_t i = 0; i < d; i++) {
                char_condition_tick(t, COND_ARMOUR);
            }
        } else {
            char_condition_clear(t, COND_ARMOUR);
        }
    }
    return d;
}

// [DR-1.0.1 #313] The level of a slain target off its side's sum (CP_313 C-2): side 0 crew_levels,
// else enemy_levels, 16-bit.
static void levels_off(bool crew, const CHARACTER *t)
{
    if (crew) {
        g_otc.crew_levels = hit_s16((int32_t)g_otc.crew_levels - t->level);
    } else {
        g_otc.enemy_levels = hit_s16((int32_t)g_otc.enemy_levels - t->level);
    }
}

// [DR-1.0.1 #313] weapon's blows by attacker on target (CP_313 C-2, D-10; GD-1.0.1 PD-31, §13
// lines 520-526). A thief's backstab: class 40h, range[0] below 2, the facings equal. The
// attacker's 6 cleared and the order figure's flags bit 0. For each blow below (int8)attacks:
// need_roll, a draw rand x 20 / 8000h at or above it a hit (result 1, r's hits + 1); with
// damage_sm's count nonzero, damage_roll, the slot (outside 0-2 proc_fatal(FATAL_PORT, 0,
// "attack_resolve") before its read: AD-12 (c)), condition_effects, then the target's hp - d,
// foe_bits 800h, r's damage + d; d below 1 r's unaffected + 1; else a target not disabled, or a
// missile: "BACKSTABBED" into r's verb for a backstab, killed (hp below 0 from above 0, its level
// off its side's sum) or injured; a disabled target in melee hp -10, killed when it had hp above
// 0, its level off enemy_levels only for side 1 with hp above 0, else off crew_levels (line 522);
// then the target's 33h cleared. Every r write is guarded by r. The order's figure through
// deck_order_figure; the names' NUL guards (AD-12 (c)). On g_otc and g_rand. Original: OTC
// attack_resolve (OVL21:051F)
int16_t attack_resolve(CHARACTER *attacker, CHARACTER *target, ITEM *weapon,
                       FIGURE_POS *attacker_pos, FIGURE_POS *target_pos, ATTACK_RESULT *r,
                       int16_t target_side, int16_t slot)
{
    SJ_TRACE_FN();
    const char *fn = "attack_resolve";
    int16_t result = 0;
    bool backstab = attacker->class_bits == CLASS_THIEF &&
                    weapon->range[0] < THIEF_BACKSTAB_RANGE &&
                    attacker_pos->facing == target_pos->facing;
    char_condition_clear(attacker, COND_INVISIBLE);
    FIGURE *fig = deck_order_figure(&g_otc, fn);
    fig->flags = (uint8_t)(fig->flags & 0xFE);
    bool missile = (weapon->use & USE_MISSILE) != 0;
    for (int16_t blow = 0; blow < hit_s8(weapon->attacks); blow++) {
        int16_t hp0 = target->hp;
        BlowNeed b;
        int16_t need = need_roll(attacker, target, weapon, backstab, &b, r);
        int16_t roll = hit_s16((int32_t)brand_rand(&g_rand) * 20 / 0x8000);
        if (roll < need) {
            continue;
        }
        result = 1;
        if (r != NULL) {
            r->hits = hit_s16((int32_t)r->hits + 1);
        }
        if (weapon->damage_sm.count == 0) {
            continue;
        }
        int16_t d = damage_roll(attacker, target, weapon, backstab, &b);
        if (slot < 0 || slot >= ATTACK_SLOTS) {
            proc_fatal(FATAL_PORT, 0, fn);
        }
        slot_effects(&attacker->attacks[slot], target, fn);
        d = condition_effects(attacker, target, d, fn);
        target->hp = hit_s16((int32_t)target->hp - d);
        target->foe_bits |= FOE_HIT;
        if (r != NULL) {
            r->damage = hit_s16((int32_t)r->damage + d);
        }
        if (d < 1) {
            if (r != NULL) {
                r->unaffected = hit_s16((int32_t)r->unaffected + 1);
            }
            continue;
        }
        if (b.disabled == 0 || missile) {
            if (backstab && r != NULL) {
                memcpy(r->verb, str_backstabbed, sizeof str_backstabbed);
            }
            if (target->hp < 0 && hp0 > 0) {
                if (r != NULL) {
                    r->killed = hit_s16((int32_t)r->killed + 1);
                }
                levels_off(target_side == 0, target);
            } else if (r != NULL) {
                r->injured = hit_s16((int32_t)r->injured + 1);
            }
        } else {
            target->hp = HP_SLAIN;
            if (r != NULL && hp0 > 0) {
                r->killed = hit_s16((int32_t)r->killed + 1);
            }
            levels_off(target_side == 0 || hp0 < 1, target);
        }
        char_condition_clear(target, COND_AID);
    }
    return result;
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
