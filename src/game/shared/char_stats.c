// [DR-1.0.1 #98] game/shared's character rules (TA-1.0.1.4 §4.4, AD-1, AD-9 (a), (h); GD-1.0.1
// PD-63, RL-5; coding plan CP_98 D-2, D-4): SJ_decomp src/common/char_stats.c's module (SJ OVL05,
// OTC OVL11, SF3 OVL15), its five functions in its order with their tables as const data under
// their names. Behaviour: SJ_decomp docs/game/characters.md "Rules (OVL05) and their tables".
// The original copies each table to the stack before indexing it; within a table that changes
// nothing, and past a table's end §4.4 states what it shows (char_update_ac, char_update_thac0).
#include "game/shared/shared.h"

#include "engine/proc/proc.h"
#include "engine/trace/trace.h"
#include "game/world/world.h"

#include <stddef.h>
#include <stdint.h>

// AC bonus by DEX 0-18 (SJ DGROUP:0C20).
static const int8_t g_dex_ac_adjust[19] = {0, -5, -5, -4, -3, -2, -1, 0, 0, 0,
                                           0, 0,  0,  0,  1,  2,  3,  4, 4};
// THAC0 by level (SJ DGROUP:0C33, 0C48, 0C5D, 0C77).
static const int8_t g_thac0_warrior[21] = {20, 20, 20, 18, 18, 16, 16, 14, 14, 12, 10,
                                           10, 8,  8,  6,  6,  4,  4,  4,  4,  4};
static const int8_t g_thac0_priest[21] = {21, 20, 20, 20, 18, 18, 18, 16, 16, 16, 16,
                                          14, 14, 14, 12, 10, 14, 10, 8,  8,  8};
static const int8_t g_thac0_wizard[26] = {21, 20, 20, 20, 20, 20, 19, 19, 19, 19, 19, 16, 16,
                                          16, 16, 16, 13, 13, 13, 13, 13, 11, 11, 11, 11, 11};
static const int8_t g_thac0_rogue[25] = {21, 20, 20, 20, 20, 19, 19, 19, 19, 16, 16, 16, 16,
                                         14, 14, 14, 14, 12, 12, 12, 12, 10, 10, 10, 10};
// The experience a level needs, levels 1-12 (SJ DGROUP:0C90, 0CC0, 0CF0, 0D20, 0D50).
static const int32_t g_xp_fighter[12] = {0,     2000,   4000,   8000,   16000,  32000,
                                         64000, 125000, 250000, 500000, 750000, 1000000};
static const int32_t g_xp_ranger_paladin[12] = {0,     2250,   4500,   9000,   18000,  36000,
                                                75000, 150000, 300000, 600000, 900000, 1200000};
static const int32_t g_xp_mage[12] = {0,     2500,  5000,   10000,  20000,  40000,
                                      60000, 90000, 135000, 250000, 375000, 750000};
static const int32_t g_xp_cleric[12] = {0,     1500,   3000,   6000,   13000,  27500,
                                        55000, 110000, 225000, 450000, 675000, 900000};
static const int32_t g_xp_thief[12] = {0,     1250,  2500,   5000,   10000,  20000,
                                       40000, 70000, 110000, 160000, 220000, 440000};

// The places of the THAC0 tables in char_update_thac0's frame, counted from its lowest byte
// (bp-60h, 0x3b419-0x3b45e): rogue 0-24, an unset byte (25), wizard 26-51, priest 52-72, an unset
// byte (73), warrior 74-94, an unset byte (95), then past the frame.
enum {
    THAC0_ROGUE_AT = 0,
    THAC0_WIZARD_AT = 26,
    THAC0_PRIEST_AT = 52,
    THAC0_WARRIOR_AT = 74,
    THAC0_FRAME_END = 95
};

// The 8-bit sum's byte as the signed char the original stores (records.c's records_s8).
static int8_t stats_s8(uint8_t v) { return (int8_t)((int)v - (int)((v & 0x80u) << 1)); }

// Original: SJ char_update_ac (OVL05:0000)
void char_update_ac(CHARACTER *ch, const ITEM *items)
{
    SJ_TRACE_FN();
    if (items != NULL) {
        ch->ac_bonus = 0;
        for (int i = 0; i < 16; i++) {
            const ITEM *it = &items[i];
            if ((it->flags & 0x40u) != 0 && (it->ac_base != 0 || it->ac_magic != 0)) {
                // Two 8-bit adds, each wrapping as the original's byte does.
                ch->ac_bonus = stats_s8((uint8_t)((uint8_t)ch->ac_bonus + (uint8_t)it->ac_base));
                ch->ac_bonus = stats_s8((uint8_t)((uint8_t)ch->ac_bonus + (uint8_t)it->ac_magic));
            }
        }
    }
    // With items NULL the old bonus stays and the DEX entry is added again (the quirk, kept).
    uint8_t dex = ch->abilities[5];
    // GD-1.0.1 PD-63: above 18 the original read an unset stack byte; the DEX-18 entry stands in.
    dex = dex > 18 ? 18 : dex;
    ch->ac_bonus = stats_s8((uint8_t)((uint8_t)ch->ac_bonus + (uint8_t)g_dex_ac_adjust[dex]));
}

// The byte at place at of char_update_thac0's frame: a table entry, or FATAL_PORT for an unset
// byte or a place past the frame, before any read (TA-1.0.1.4 §4.4, AD-9 (h)).
static int8_t thac0_frame_entry(int at)
{
    if (at >= THAC0_WARRIOR_AT && at < THAC0_FRAME_END) {
        return g_thac0_warrior[at - THAC0_WARRIOR_AT];
    }
    if (at >= THAC0_PRIEST_AT && at < THAC0_PRIEST_AT + 21) {
        return g_thac0_priest[at - THAC0_PRIEST_AT];
    }
    if (at >= THAC0_WIZARD_AT && at < THAC0_WIZARD_AT + 26) {
        return g_thac0_wizard[at - THAC0_WIZARD_AT];
    }
    if (at >= THAC0_ROGUE_AT && at < THAC0_ROGUE_AT + 25) {
        return g_thac0_rogue[at - THAC0_ROGUE_AT];
    }
    proc_fatal(FATAL_PORT, 0, "char_update_thac0");
}

// Original: SJ char_update_thac0 (OVL05:00D9). The class picks the table, any value outside the six
// the warrior table (0x3b483, 0x3b490); a level past its table reads the next copy in the frame
// (GD-1.0.1 RL-5: SF3's citadel LICH at levels 26-30 takes priest entries 0-4).
void char_update_thac0(CHARACTER *ch)
{
    SJ_TRACE_FN();
    int base;
    switch (ch->class_bits) {
    case 0x01:
        base = THAC0_PRIEST_AT;
        break;
    case 0x20:
        base = THAC0_WIZARD_AT;
        break;
    case 0x40:
        base = THAC0_ROGUE_AT;
        break;
    default: // 4, 8, 10h and every other value
        base = THAC0_WARRIOR_AT;
        break;
    }
    // The original's cbw: the byte sign-extended into the word.
    ch->thac0 = (int16_t)thac0_frame_entry(base + (int)ch->level);
}

// Original: SJ char_condition_clear (OVL05:01F8). Clears only the first matching slot's code;
// condition 0 matches an empty slot, as in the original.
void char_condition_clear(CHARACTER *ch, int16_t condition)
{
    SJ_TRACE_FN();
    int i = 0;
    while (i < 10 && (int16_t)ch->conditions[i].code != condition) {
        i++;
    }
    if (i != 10) {
        ch->conditions[i].code = 0;
    }
}

// Original: SJ char_has_condition (OVL05:0232)
int16_t char_has_condition(const CHARACTER *ch, int16_t condition)
{
    SJ_TRACE_FN();
    for (int i = 0; i < 10; i++) {
        if ((int16_t)ch->conditions[i].code == condition) {
            return 1;
        }
    }
    return 0;
}

// Original: SJ level_for_experience (OVL05:0263). The highest of the 12 thresholds xp reaches
// (signed 32-bit compares), plus 1. A class outside the six left SI unset in the original:
// FATAL_PORT (TA-1.0.1.4 AD-9 (a)).
int16_t level_for_experience(int16_t class_bits, int32_t xp)
{
    SJ_TRACE_FN();
    const int32_t *table;
    switch (class_bits) {
    case 0x04:
        table = g_xp_fighter;
        break;
    case 0x08:
    case 0x10:
        table = g_xp_ranger_paladin;
        break;
    case 0x20:
        table = g_xp_mage;
        break;
    case 0x01:
        table = g_xp_cleric;
        break;
    case 0x40:
        table = g_xp_thief;
        break;
    default:
        proc_fatal(FATAL_PORT, 0, "level_for_experience");
    }
    int16_t si = 11;
    while (si != 0 && xp < table[si]) {
        si--;
    }
    return (int16_t)(si + 1);
}
