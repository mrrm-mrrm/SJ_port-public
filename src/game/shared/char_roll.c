// [DR-1.0.1 #98] game/shared's character rolls (TA-1.0.1.4 §4.4, AD-1, AD-5; GD-1.0.1 RL-1, RL-8;
// coding plan CP_98 D-2, D-5): SJ_decomp src/common/char_roll_sj_sf3.c's module (SJ OVL09, SF3
// OVL25), its four functions in its order with their tables as const data under their names.
// Behaviour: SJ_decomp docs/game/characters.md "Rolling a character (OVL09, P5.27)", with step 3
// as the binary has it (0x3efac-0x3f05d): a STR 18 that earns no exceptional strength leaves the
// record's earlier one (GD-1.0.1 §13, kept).
//
// Each roll draws only from the stream it is given (AD-5), through brand_rand and dice_roll in the
// original's order, one draw per statement; in trace builds a draw of char_roll's own is named
// char_roll in rand.tsv, a die dice_roll.
#include "game/shared/shared.h"

#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/world/world.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

// The memsets below fill a record's own arrays by their sizes; the analyzer asks for Annex K's _s
// functions, which are not portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// A new mage's spells of levels 1, 2 and 3, in the order they are given (SJ DGROUP:113A, 1143,
// 114A).
static const uint8_t g_mage_start_spells1[9] = {6, 0, 7, 0x0D, 0x0E, 4, 0x0B, 0x0C, 0x0A};
static const uint8_t g_mage_start_spells2[7] = {0x18, 0x15, 0x16, 0x20, 0x1A, 0x14, 0x13};
static const uint8_t g_mage_start_spells3[5] = {0x29, 0x2A, 0x31, 0x27, 0x2D};
// The cleric spells a new priest lacks, 0-terminated (SJ DGROUP:114F).
static const uint8_t g_cleric_spells_excluded[5] = {4, 7, 0x0D, 0x1E, 0};
// The hit-point adjustment by CON 0-21 (SJ DGROUP:1154).
static const int8_t g_con_hp_adjust[22] = {0, -3, -2, -2, -1, -1, -1, 0, 0, 0, 0,
                                           0, 0,  0,  0,  1,  2,  2,  2, 2, 2, 0};

// The ability bytes of CHARACTER.abilities (SJ_decomp docs/game/characters.md "Records the code
// reads").
enum { STR = 0, INT = 1, WIS = 2, CON = 3, CHA = 4, DEX = 5 };

// Original: SJ ability_score_roll (OVL09:0000). 4d6 as four 1d6 dice, the first lowest dropped.
int16_t ability_score_roll(BorlandRand *rng)
{
    SJ_TRACE_FN();
    static const DICE d6 = {6, 1, 0};
    int16_t dice[4];
    for (int i = 0; i < 4; i++) {
        dice[i] = dice_roll(rng, &d6);
    }
    int16_t lowest = 99;
    int lowest_at = 0;
    for (int i = 0; i < 4; i++) {
        if (dice[i] < lowest) {
            lowest = dice[i];
            lowest_at = i;
        }
    }
    int16_t sum = 0;
    for (int i = 0; i < 4; i++) {
        if (i != lowest_at) {
            sum = (int16_t)(sum + dice[i]);
        }
    }
    return sum;
}

// The first n spells of list into the spellbook's bits.
static void spellbook_add(CHARACTER *ch, const uint8_t *list, int16_t n)
{
    for (int16_t i = 0; i < n; i++) {
        uint8_t id = list[i];
        ch->mage_spellbook[id / 8] = (uint8_t)(ch->mage_spellbook[id / 8] | (1u << (id % 8)));
    }
}

// Original: SJ mage_spellbook_init (OVL09:008E). The spellbook cleared, then the first 1d6+3,
// 1d6+1 and 1d4+1 spells of the three lists (each count within its list), then spell_lock 0.
void mage_spellbook_init(CHARACTER *ch, BorlandRand *rng)
{
    SJ_TRACE_FN();
    memset(ch->mage_spellbook, 0, sizeof ch->mage_spellbook);
    DICE d = {6, 1, 3};
    int16_t n = dice_roll(rng, &d);
    spellbook_add(ch, g_mage_start_spells1, n);
    d.bonus = 1;
    n = dice_roll(rng, &d);
    spellbook_add(ch, g_mage_start_spells2, n);
    d.sides = 4;
    d.bonus = 1;
    n = dice_roll(rng, &d);
    spellbook_add(ch, g_mage_start_spells3, n);
    ch->spell_lock = 0;
}

// Original: SJ cleric_spells_init (OVL09:01EB). All 72 bits set, then the excluded spells cleared.
void cleric_spells_init(CHARACTER *ch)
{
    SJ_TRACE_FN();
    memset(ch->cleric_spells, 0xFF, sizeof ch->cleric_spells);
    for (int i = 0; g_cleric_spells_excluded[i] != 0; i++) {
        uint8_t id = g_cleric_spells_excluded[i];
        ch->cleric_spells[id / 8] = (uint8_t)(ch->cleric_spells[id / 8] & ~(1u << (id % 8)));
    }
}

// The ability a raised to at least min.
static void ability_min(CHARACTER *ch, int a, uint8_t min)
{
    if (ch->abilities[a] < min) {
        ch->abilities[a] = min;
    }
}

// The ability a plus delta, in its byte as the original adds (abilities stay within 2-19).
static void ability_add(CHARACTER *ch, int a, int delta)
{
    ch->abilities[a] = (uint8_t)(ch->abilities[a] + delta);
}

// char_roll's hit points of a class with a reroll: per level, one die of sides plus the CON
// adjustment, rolled again while below min; with con_bonus, CON - 16 more above 16.
static void class_hp(CHARACTER *ch, BorlandRand *rng, uint8_t sides, int16_t min, bool con_bonus)
{
    const DICE d = {sides, 1, 0};
    for (int16_t i = 0; i < (int16_t)ch->level; i++) {
        int16_t die;
        do {
            die = (int16_t)(dice_roll(rng, &d) + g_con_hp_adjust[ch->abilities[CON]]);
        } while (die < min);
        ch->hp = (int16_t)(ch->hp + die);
        if (con_bonus && ch->abilities[CON] > 16) {
            ch->hp = (int16_t)(ch->hp + (ch->abilities[CON] - 16));
        }
    }
}

// Original: SJ char_roll (OVL09:025E). Rolls a character for the class, race and level already in
// the record, in the original's order (SJ_decomp src/common/char_roll_sj_sf3.c 193-487).
void char_roll(CHARACTER *ch, BorlandRand *rng)
{
    SJ_TRACE_FN();
    // 1. Experience, except for race 6: the level capped at 11, then 500-999 points at a time. The
    // condition calls level_for_experience first, so a class outside the six is AD-9 (a)'s fatal.
    // The loop runs only below the level's threshold (at most 1,200,000), so xp stays in int32_t.
    if (ch->race != 6) {
        if (ch->level > 11) {
            ch->level = 11;
        }
        while (level_for_experience((int16_t)ch->class_bits, ch->xp) < (int16_t)ch->level) {
            int32_t step = (int32_t)brand_rand(rng) * 500 / 32768;
            ch->xp = ch->xp + 500 + step;
        }
    }
    // 2. The abilities (3-18 each).
    for (int i = 0; i < 6; i++) {
        ch->abilities[i] = (uint8_t)ability_score_roll(rng);
    }
    // 3. Exceptional strength (0-99): with STR 18 only a fighter, paladin or ranger who is not a
    // halfling rolls it, and any other STR 18 keeps the record's (0x3efd8, 0x3efe4 -> 0x3f05d).
    static const DICE d10 = {10, 1, 0};
    if (ch->abilities[STR] == 18) {
        uint8_t cls = ch->class_bits;
        if ((cls == 0x04 || cls == 0x08 || cls == 0x10) && ch->race != 1) {
            int16_t v = (int16_t)((dice_roll(rng, &d10) - 1) * 10);
            v = (int16_t)(v + dice_roll(rng, &d10) - 1);
            ch->exc_str[0] = (uint8_t)v;
            ch->exc_str[1] = (uint8_t)v;
            ch->exc_str[2] = (uint8_t)v;
        }
    } else {
        ch->exc_str[0] = 0;
        ch->exc_str[1] = 0;
        ch->exc_str[2] = 0;
    }
    // 4. The race's changes and minimums, races 1-5 (race 0, 6 and above change nothing).
    switch (ch->race) {
    case 1: // halfling
        ability_add(ch, DEX, 1);
        ability_add(ch, STR, -1);
        ability_min(ch, STR, 7);
        ability_min(ch, INT, 6);
        ability_min(ch, CON, 10);
        ability_min(ch, DEX, 7);
        break;
    case 2: // half elf
        ability_min(ch, CON, 6);
        ability_min(ch, DEX, 6);
        break;
    case 3: // gnome
        ability_add(ch, INT, 1);
        ability_add(ch, WIS, -1);
        ability_min(ch, STR, 6);
        ability_min(ch, INT, 6);
        ability_min(ch, CON, 8);
        break;
    case 4: // elf
        ability_add(ch, DEX, 1);
        ability_add(ch, CON, -1);
        ability_min(ch, DEX, 6);
        ability_min(ch, CON, 7);
        ability_min(ch, INT, 8);
        ability_min(ch, CHA, 8);
        break;
    case 5: // dwarf
        ability_add(ch, CON, 1);
        ability_add(ch, CHA, -1);
        ability_min(ch, STR, 8);
        ability_min(ch, CON, 11);
        break;
    default:
        break;
    }
    // 5. The class's minimums and hit points: one die a level plus the CON adjustment, rerolled
    // below the class's minimum; the d10 classes add CON - 16 above 16. hp stays within int16_t
    // (race 6 at level 255 reaches at most 3,825).
    static const DICE d4 = {4, 1, 0};
    ch->hp = 0;
    int16_t level = (int16_t)ch->level;
    switch (ch->class_bits) {
    case 0x08: // paladin
        ability_min(ch, STR, 12);
        ability_min(ch, CON, 9);
        ability_min(ch, WIS, 13);
        ability_min(ch, CHA, 17);
        class_hp(ch, rng, 10, 4, true);
        cleric_spells_init(ch);
        break;
    case 0x00: // as a fighter
    case 0x04: // fighter
        ability_min(ch, STR, 9);
        class_hp(ch, rng, 10, 4, true);
        break;
    case 0x10: // ranger
        ability_min(ch, STR, 13);
        ability_min(ch, INT, 13);
        ability_min(ch, CON, 14);
        ability_min(ch, WIS, 14);
        ability_min(ch, DEX, 13);
        class_hp(ch, rng, 10, 4, true);
        break;
    case 0x01: // cleric
        ability_min(ch, WIS, 9);
        class_hp(ch, rng, 8, 3, false);
        cleric_spells_init(ch);
        break;
    case 0x20: // mage: no reroll
        ability_min(ch, INT, 10);
        for (int16_t i = 0; i < level; i++) {
            int16_t die = dice_roll(rng, &d4);
            ch->hp = (int16_t)(ch->hp + die + g_con_hp_adjust[ch->abilities[CON]]);
        }
        if (ch->race != 6) {
            mage_spellbook_init(ch, rng);
        }
        break;
    case 0x40: // thief
        ability_min(ch, DEX, 9);
        class_hp(ch, rng, 6, 2, false);
        break;
    default: // any other class: no minimum, no hit points
        break;
    }
    // 6. Race 6: the fixed hit points, or the record's hit dice when they are 0.
    if (ch->race == 6) {
        if (ch->fixed_hp == 0) {
            ch->hp = dice_roll(rng, &ch->hit_dice);
        } else {
            ch->hp = ch->fixed_hp;
        }
    }
    // 7. The copies; 0 hit points become 1-3 (a negative value stays); THAC0.
    for (int i = 0; i < 6; i++) {
        ch->abilities3[i] = ch->abilities[i];
        ch->abilities2[i] = ch->abilities[i];
    }
    ch->xp_copy = ch->xp;
    ch->exc_str[2] = ch->exc_str[0];
    ch->exc_str[1] = ch->exc_str[0];
    if (ch->hp == 0) {
        ch->hp = (int16_t)((int32_t)brand_rand(rng) * 3 / 32768 + 1);
    }
    ch->hp_max = ch->hp;
    ch->hp_copy = ch->hp;
    char_update_thac0(ch);
    // 8. Gold: for each level i (1 ... L), i rolls of d100. At most L(L + 1) / 2 = 32,640 rolls of
    // 100, so gold stays within int32_t.
    static const DICE d100 = {100, 1, 0};
    ch->gold = 0;
    for (int16_t i = 0; i < level; i++) {
        for (int16_t j = 0; j <= i; j++) {
            ch->gold += dice_roll(rng, &d100);
        }
    }
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
