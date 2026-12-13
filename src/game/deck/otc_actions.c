// [DR-1.0.1 #314] game/deck's OVL10 (TA-1.0.1.10 §4.1, §4.2, §4.6, §4.7, §4.11, AD-4, AD-9, AD-12,
// AD-13, AD-18; GD-1.0.1 RL-1, RL-5, PD-27, PD-39, PD-58, PD-59, PD-89, PD-90, §13; coding plan
// CP_314 D-1 to D-12): the panel's attack, TURN UNDEAD, HEAL and LAY ON HANDS, the walk's aid, VIEW
// and QUICK, the saving throws and USE, combat_attack_member, combat_attack, turn_undead,
// combat_heal, walk_render_aid, combat_view_control, item_target_mode, save_number_base,
// char_save_number and item_use (SJ_decomp src/otc/OVL10.c; docs/game/otc-attacks.md "Saving
// throws", "The other panel actions", "Quirks (P5.64)"; docs/game/otc-spells.md "Quirks"), as the
// original in its offset order, with the tables and strings they read.
#include "game/deck/deck.h"
#include "deck_internal.h"

#include "audio/audio.h"
#include "engine/draw/draw.h"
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

// snprintf, memchr, memcpy and memset are bounded here; the analyzer asks for Annex K's _s forms,
// which are not portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// The original's constants (CP_314 C-2, D-1): the conditions, the immunity bits, the attack slot's
// flags, the item's use bits and types, the classes and races, the targeting modes, the colours,
// the sound, the sheet's place and flags, the item records, the record size and the error codes.
enum {
    COND_AFRAID = 0x08,
    COND_CONFUSED = 0x0D,
    COND_SAVE_K0_MINUS2 = 0x19,
    COND_SAVE_K5_MINUS2 = 0x1A,
    COND_HASTE = 0x1D,
    COND_STUNNED = 0x1F,
    COND_MINOR_GLOBE = 0x20,
    COND_PARALYSED = 0x22,
    COND_SAVE_K5_MINUS3 = 0x2B,
    COND_SAVE_K0_MINUS3 = 0x2C,
    COND_SLOW = 0x30,
    COND_TURNED = 0x32,
    COND_AID = 0x33,
    IMMUNE_KIND_0 = 0x80,
    IMMUNE_KIND_5 = 0x100,
    IMMUNE_KIND_1 = 0x400,
    IMMUNE_KIND_4 = 0x800,
    IMMUNE_KIND_7 = 0x4000,
    SLOT_WEAPON = 0x01,
    SLOT_NATURAL = 0x02,
    SLOT_PARALYSE = 0x40,
    SLOT_MIND_BLAST = 0x01,
    SLOT_CONFUSE = 0x40,
    SLOT_FEAR = 0x1000,
    ATTACK_SLOTS = 3,
    USE_MISSILE = 0x01,
    USE_AREA = 0x02,
    USE_FRIEND = 0x04,
    USE_ENEMY = 0x08,
    USE_EITHER = 0x10,
    ITEM_NAMED = 0x01,
    TYPE_ARMOUR = 0x09,
    TYPE_WEAPON = 0x0A,
    FOE_UNDEAD = 0x01,
    CLASS_CLERIC = 0x01,
    CLASS_CLERIC_2 = 0x02,
    CLASS_FIGHTER = 0x04,
    CLASS_PALADIN = 0x08,
    CLASS_RANGER = 0x10,
    CLASS_MAGE = 0x20,
    CLASS_THIEF = 0x40,
    RACE_DWARF = 5,
    RACE_MONSTER = 6,
    AB_INT = 1,
    AB_WIS = 2,
    MODE_AREA = 0,
    MODE_EITHER = 1,
    MODE_OTHER_SIDE = 2,
    MODE_OWN_SIDE = 3,
    MODE_VIEW = 4,
    MODE_HEAL = 5,
    VIEW_QUICK = 2,
    VIEW_MODE_ANY = 1,
    TURN_RANGE = 10,
    HEAL_RANGE = 1,
    GUI_LIGHT = 0xB0,
    GUI_FACE = 0xB7,
    GUI_DARK = 0xBF,
    GUI_LIGHT_OTC = 0x30,
    GUI_FACE_OTC = 0x34,
    GUI_DARK_OTC = 0x3D,
    COLOR_MESSAGE = 0x0F,
    COLOR_BOX = 0xB0,
    SOUND_USE = 0x1A,
    SOUND_VOLUME = 6000,
    SOUND_PAN = 6001,
    SHEET_X = 0xB5,
    SHEET_ACTIVE = 0x18,
    SHEET_OTHER = 0x0C,
    PIM_RECORDS = 16,
    HP_SLAIN = -10,
    TURN_ROWS = 15,
    TURN_TABLE = 195,
    TURN_INDEX_MAX = 210,
    DWARF_FAILS = 20,
    LEVEL_EXTRA_BLOWS = 6,
    SAVE_GROUPS = 4,
    SAVE_CATEGORIES = 5,
    ERROR_VIEW_PIM = 0x36F,
    ERROR_VIEW_PIM_2 = 0x396
};

// OTC DGROUP 105C-11F1 (OTC.bin; CP_314 C-3, D-3; GD-1.0.1 RL-5): g_turn_undead_table (105C, 13 x
// 15) and g_destroy_undead_table (111F, 13 x 15), then the 16 bytes the destroy table's reads run
// into past its end (11E2-11F1: "SHOOTS\0SWINGS\0%s"), one block so that turn_undead's reads at an
// index of 195-210 (a level-12 cleric against a member 0 of level 15-30, the citadel's lich) read
// the original's bytes: turn 99 and destroy those 16.
static const int8_t turn_undead_bytes[406] = {
    /* 105C g_turn_undead_table */
    99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, /* row 0 */
    99, 10, 13, 16, 19, 20, 99, 99, 99, 99, 99, 99, 99, 99, 99, /* row 1 */
    99, 7, 10, 13, 16, 19, 20, 99, 99, 99, 99, 99, 99, 99, 99,  /* row 2 */
    99, 4, 7, 10, 13, 16, 19, 20, 99, 99, 99, 99, 99, 99, 99,   /* row 3 */
    99, 0, 4, 7, 10, 13, 16, 19, 20, 99, 99, 99, 99, 99, 99,    /* row 4 */
    99, 0, 0, 4, 7, 10, 13, 16, 19, 20, 99, 99, 99, 99, 99,     /* row 5 */
    99, 0, 0, 0, 4, 7, 10, 13, 16, 19, 20, 99, 99, 99, 99,      /* row 6 */
    99, 0, 0, 0, 0, 4, 7, 10, 13, 16, 19, 20, 99, 99, 99,       /* row 7 */
    99, 0, 0, 0, 0, 0, 4, 7, 10, 13, 16, 19, 20, 99, 99,        /* row 8 */
    99, 0, 0, 0, 0, 0, 0, 4, 7, 10, 13, 16, 19, 20, 99,         /* row 9 */
    99, 0, 0, 0, 0, 0, 0, 0, 4, 7, 10, 13, 16, 19, 20,          /* row 10 */
    99, 0, 0, 0, 0, 0, 0, 0, 0, 4, 7, 10, 13, 16, 19,           /* row 11 */
    99, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 7, 10, 13, 16,            /* row 12 */
    /* 111F g_destroy_undead_table */
    99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, /* row 0 */
    99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, /* row 1 */
    99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, /* row 2 */
    99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, /* row 3 */
    99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, /* row 4 */
    99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, /* row 5 */
    99, 0, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99,  /* row 6 */
    99, 0, 0, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99,   /* row 7 */
    99, 0, 0, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99,   /* row 8 */
    99, 0, 0, 0, 0, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99,     /* row 9 */
    99, 0, 0, 0, 0, 0, 99, 99, 99, 99, 99, 99, 99, 99, 99,      /* row 10 */
    99, 0, 0, 0, 0, 0, 99, 99, 99, 99, 99, 99, 99, 99, 99,      /* row 11 */
    99, 0, 0, 0, 0, 0, 99, 99, 99, 99, 99, 99, 99, 99, 99,      /* row 12 */
    /* 11E2 past the destroy table (GD-1.0.1 RL-5): "SHOOTS\0SWINGS\0%s" */
    83, 72, 79, 79, 84, 83, 0, 83, 87, 73, 78, 71, 83, 0, 37, 115};
_Static_assert(sizeof turn_undead_bytes == 406, "CP_314 D-3: the turn tables and 16 bytes past");

// OTC DGROUP 1950's switch (CP_314 C-2, D-4): {base, k} for each class group and category; the
// number is base - floor(L x k / 4096). Group 3's category 4 is GD-1.0.1 PD-27's, and every group's
// category 1 GD-1.0.1 PD-90's (TA-1.0.1.10 AD-18): the original returns an uninitialized word for
// both.
typedef struct SaveBase {
    int16_t base;
    int16_t k;
} SaveBase;
static const SaveBase save_bases[SAVE_GROUPS][SAVE_CATEGORIES] = {
    {{14, 0xA5B}, {16, 0xA5B}, {15, 0xA5B}, {17, 0xC3D}, {17, 0xA5B}}, /* 0 warriors, monsters */
    {{14, 0x493}, {11, 0x618}, {13, 0x61A}, {15, 0x618}, {12, 0x618}}, /* 1 mages */
    {{10, 0x6BC}, {14, 0x6BC}, {13, 0x6BC}, {16, 0x6BC}, {15, 0x6BC}}, /* 2 clerics */
    {{13, 0x3CF}, {14, 0x618}, {12, 0x618}, {16, 0x3CF}, {15, 0x618}}, /* 3 thieves */
};

// OTC DGROUP 11E2-1462 (OTC.bin; CP_314 C-3, D-1): the actions' strings. The six combat_message
// takes are writable, as the original's DGROUP: combat_message's split would cut them in place
// (CP_306 R-7; CP_309 D-8). 132B "YOU HAVE NO WEAPON READY", dead (C-4), has no copy.
static const char str_verb_shoots[] = "SHOOTS";                                           /* 11E2 */
static const char str_verb_swings[] = "SWINGS";                                           /* 11E9 */
static const char str_slowed_misses_fmt[] = "%s, IS SLOWED AND MISSES AN ATTACK.";        /* 11F0 */
static const char str_does_mind_blast_fmt[] = "%s DOES MIND BLAST.";                      /* 1214 */
static const char str_squad_stunned_fmt[] = "%d of SQUAD %s STUNNED!";                    /* 1228 */
static const char str_is_stunned_fmt[] = "%s IS STUNNED!";                                /* 1240 */
static const char str_squad_unaffected_fmt[] = "SQUAD %s, IS UNAFFECTED BY MIND-BLAST.!"; /* 124F */
static const char str_unaffected_fmt[] = "%s IS UNAFFECTED BY MIND-BLAST!";               /* 1277 */
static const char str_squad_paralysed_fmt[] = "%d of SQUAD %s PARALYSED!";                /* 1297 */
static const char str_is_paralysed_fmt[] = "%s IS PARALYSED!";                            /* 12B1 */
static const char str_squad_confused_fmt[] = "%d of SQUAD %s CONFUSED!";                  /* 12C2 */
static const char str_is_confused_fmt[] = "%s IS CONFUSED!";                              /* 12DB */
static const char str_squad_afraid_fmt[] = "%d of SQUAD %s AFRAID!";                      /* 12EB */
static const char str_is_afraid_fmt[] = "%s IS AFRAID!";                                  /* 1302 */
static const char str_verb_attacks[] = "ATTACKS";                                         /* 1310 */
static const char str_you_are_killed_fmt[] = "%s YOU ARE KILLED.";                        /* 1318 */
static char str_destroy_undead[] = "YOU DESTROY THE UNDEAD!";                             /* 1344 */
static char str_turn_undead[] = "YOU TURN THE UNDEAD.";                                   /* 135C */
static char str_no_effect[] = "NO EFFECT!";                                               /* 1371 */
static const char str_only_clerics_turn[] = "ONLY CLERICS CAN TURN UNDEAD.";              /* 137C */
static const char str_lay_on_hands[] = "LAY ON HANDS?";                                   /* 139A */
static char str_render_aid_lay_on_hands[] = "YOU RENDER AID AND LAY ON HANDS.";           /* 13A8 */
static char str_render_aid[] = "YOU RENDER AID.";                                         /* 13C9 */
static char str_aid_rendered_all[] = "AID IS RENDERED UNTO ALL YOUR CREW.";               /* 13D9 */
static const char str_view_default_pim[] = "default.pim";                                 /* 13FD */
static const char str_view_mode_r[] = "r";                                                /* 1409 */
static const char str_make_under_control_fmt[] = "MAKE %s UNDER %s CONTROL.";             /* 140B */
static const char str_control_your[] = "YOUR";                                            /* 1425 */
static const char str_control_computer[] = "COMPUTER";                                    /* 142A */
static const char str_fails_to_work_fmt[] = "THE %s FAILS TO WORK.";                      /* 1433 */
static const char str_no_usable_items[] = "YOU HAVE NO USABLE ITEMS.";                    /* 1449 */

// ------------------------------------------------------------------------------ helpers

// The original's 16-bit word of v, read as signed (otc_items.c's items_s16, copied: CP_310 D-2's
// precedent).
static int16_t act_s16(int32_t v)
{
    uint16_t u = (uint16_t)((uint32_t)v & 0xFFFFu);
    return u < 0x8000u ? (int16_t)u : (int16_t)((int32_t)u - 0x10000);
}

// The original's |v| in 16 bits, (v ^ s) - s with s the sign word (cwd), so -32768 stays -32768.
static int16_t act_abs16(int16_t v)
{
    int32_t s = v < 0 ? -1 : 0;
    return act_s16(((int32_t)v ^ s) - s);
}

// A draw of rand x n / 8000h, the original's 16-bit quotient.
static int16_t act_draw(int16_t n) { return act_s16((int32_t)brand_rand(&g_rand) * n / 0x8000); }

// TA-1.0.1.10 AD-12 (c) (CP_306 D-7's rule; CP_314 C-4, D-2): c's name when it holds a NUL in its
// 26 bytes, else proc_fatal(FATAL_PORT, 0, fn) before a format reads past the field.
static const char *act_name(const CHARACTER *c, const char *fn)
{
    if (memchr(c->name, '\0', sizeof c->name) == NULL) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    return c->name;
}

// The same guard on an item's name of size bytes (CP_314 C-4, D-2).
static const char *act_item_name(const char *name, size_t size, const char *fn)
{
    if (memchr(name, '\0', size) == NULL) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    return name;
}

// floor(v / 4096) for either sign: LXRSH's arithmetic shift by 12, with no implementation-defined
// right shift of a negative value (CP_314 C-2, D-2).
static int32_t act_floor12(int32_t v) { return v >= 0 ? v / 4096 : -((-v + 4095) / 4096); }

// The blows of one attack slot (CP_314 C-2, D-2): 1; with class_rule, on an odd round 2 for
// class_bits exactly 4, 8 or 10h above level 6; x 2 hasted (1Dh), / 2 slowed (30h); a slowed 0
// shows
// "%s, IS SLOWED AND MISSES AN ATTACK." (0Fh) on an even round and is 1 on an odd one.
static int16_t act_blows(CHARACTER *attacker, bool class_rule, const char *fn)
{
    int16_t blows = 1;
    uint8_t cb = attacker->class_bits;
    if (class_rule && attacker->level > LEVEL_EXTRA_BLOWS &&
        (cb == CLASS_FIGHTER || cb == CLASS_PALADIN || cb == CLASS_RANGER)) {
        blows = (g_otc.round & 1) == 0 ? 1 : 2;
    }
    if (char_has_condition(attacker, COND_HASTE) != 0) {
        blows = (int16_t)(blows * 2);
    }
    if (char_has_condition(attacker, COND_SLOW) != 0) {
        blows = (int16_t)(blows / 2);
        if (blows == 0) {
            if ((g_otc.round & 1) == 0) {
                snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_slowed_misses_fmt,
                         act_name(attacker, fn));
                combat_message(g_sprintf_buf, COLOR_MESSAGE);
            } else {
                blows = 1;
            }
        }
    }
    return blows;
}

// The attacker's xp + the slain target's xp_value, the original's 32-bit add with carry, wrapping
// as its two words do (CP_314 C-2, D-2).
static void act_xp(CHARACTER *attacker, const CHARACTER *target)
{
    uint32_t sum = (uint32_t)attacker->xp + (uint32_t)target->xp_value;
    attacker->xp = sum <= (uint32_t)INT32_MAX
                       ? (int32_t)sum
                       : (int32_t)(sum - (uint32_t)INT32_MAX - 1u) - INT32_MAX - 1;
}

// One blow on target (CP_314 C-2): a member picked by figure_target_member; none, nothing. Else
// attack_resolve with weapon, the attacker's xp on a slain member (hp below 1), the member written
// at its index and freed.
static void act_blow(CHARACTER *attacker, FIGURE *target, ITEM *weapon, FIGURE_POS *attacker_pos,
                     FIGURE_POS *target_pos, ATTACK_RESULT *r, int16_t slot, bool natural)
{
    int16_t member = 0;
    CHARACTER *m = figure_target_member(&g_otc, target, &member, &g_rand);
    if (m == NULL) {
        return;
    }
    ITEM claw;
    if (natural) {
        natural_attack_item(&claw, attacker, slot);
        weapon = &claw;
    }
    (void)attack_resolve(attacker, m, weapon, attacker_pos, target_pos, r, target->side, slot);
    if (m->hp < 1) {
        act_xp(attacker, m);
    }
    figure_member_write(&g_otc, m, target, member);
    mem_free(m, NULL);
}

// Member 0's name of target in one_fmt (a figure of one member) or with count in squad_fmt, as a
// message (0Fh) (CP_314 C-2).
static void act_target_message(FIGURE *target, int16_t count, const char *one_fmt,
                               const char *squad_fmt, const char *fn)
{
    CHARACTER *m0 = figure_member_read(&g_otc, target, 0);
    const char *name = act_name(m0, fn);
    if (target->members < 2) {
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, one_fmt, name);
    } else {
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, squad_fmt, (int)count, name);
    }
    combat_message(g_sprintf_buf, COLOR_MESSAGE);
    mem_free(m0, NULL);
}

// The paralysis, confusion and fear of one slot, the original's three copies in one (CP_314 C-2,
// D-2): every member read, n = char_save_number(m, 4, 7, 99), a draw rand x 20 below n gives code
// for {4, count, 0} rounds (char_condition_add: not renewed), the write, able - 1 (8-bit) and the
// count; each freed. A nonzero count shows member 0's name.
static void act_disable(FIGURE *target, int16_t code, uint8_t count, const char *one_fmt,
                        const char *squad_fmt, const char *fn)
{
    DICE dice = {4, count, 0};
    int16_t taken = 0;
    for (int16_t i = 0; i < (int16_t)target->members; i++) {
        CHARACTER *m = figure_member_read(&g_otc, target, i);
        int16_t n = char_save_number(m, 4, 7, 99);
        if (act_draw(20) < n) {
            int16_t rounds = dice_roll(&g_rand, &dice);
            char_condition_add(m, code, (uint8_t)rounds);
            figure_member_write(&g_otc, m, target, i);
            target->able = (uint8_t)(target->able - 1);
            taken++;
        }
        mem_free(m, NULL);
    }
    if (taken != 0) {
        act_target_message(target, taken, one_fmt, squad_fmt, fn);
    }
}

// The mind blast (CP_314 C-2): "%s DOES MIND BLAST." (0Fh); every member read, a draw rand x 20
// below 20 - (INT + WIS) / 4 stuns it (1Fh for rand x 6 + 2 rounds), written, able - 1 (8-bit),
// counted; each freed. Then member 0's name in the stunned or unaffected forms.
static void act_mind_blast(CHARACTER *attacker, FIGURE *target, const char *fn)
{
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_does_mind_blast_fmt, act_name(attacker, fn));
    combat_message(g_sprintf_buf, COLOR_MESSAGE);
    int16_t stunned = 0;
    for (int16_t i = 0; i < (int16_t)target->members; i++) {
        CHARACTER *m = figure_member_read(&g_otc, target, i);
        int16_t need =
            (int16_t)(20 - (int16_t)(((uint16_t)m->abilities[AB_INT] + m->abilities[AB_WIS]) / 4));
        if (act_draw(20) < need) {
            int16_t rounds = act_s16((int32_t)act_draw(6) + 2);
            char_condition_add(m, COND_STUNNED, (uint8_t)rounds);
            figure_member_write(&g_otc, m, target, i);
            target->able = (uint8_t)(target->able - 1);
            stunned++;
        }
        mem_free(m, NULL);
    }
    if (stunned == 0) {
        CHARACTER *m0 = figure_member_read(&g_otc, target, 0);
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf,
                 target->members < 2 ? str_unaffected_fmt : str_squad_unaffected_fmt,
                 act_name(m0, fn));
        combat_message(g_sprintf_buf, COLOR_MESSAGE);
        mem_free(m0, NULL);
    } else {
        act_target_message(target, stunned, str_is_stunned_fmt, str_squad_stunned_fmt, fn);
    }
}

// The weapon's short range below both distances (CP_314 C-2; GD-1.0.1 §13 line 513).
static bool act_out_of_range(const ITEM *weapon, int16_t dx, int16_t dy)
{
    return weapon->range[0] < dx && weapon->range[0] < dy;
}

// An item's flags, quantity, charges and effects into slot; with with_id its id too (CP_314 C-2,
// D-2).
static void act_slot_copy(COMBAT_ITEM *slot, const ITEM *item, bool with_id)
{
    if (with_id) {
        slot->id = item->id;
    }
    slot->flags = item->flags;
    slot->quantity = item->quantity;
    slot->charges = item->charges;
    memcpy(slot->effects, item->effects, sizeof slot->effects);
}

// ------------------------------------------------------------------------------ the attacks

// One combatant's attack slots on target (CP_314 C-2, C-4, D-2, D-6; GD-1.0.1 §13 lines 512-514,
// 526): dx and dy the 16-bit distances; for each slot below attack_count, a draw rand x 100 at or
// below its chance (0 fires on a draw of 0) uses it, and then, in this order: a weapon (flags_a 1)
// out of range skips the rest of the slot, else animate and report 7, the verb, the blows
// (act_blows with the class rule) each on a member through act_blow; a mind blast (flags_b 1); a
// paralysis (flags_a 40h, 22h for 2d4), a confusion (flags_c 40h, 0Dh for 3d4) and a fear (flags_c
// 1000h, 8 for 1d4, out of range skipping the rest of the slot) through act_disable; a natural
// attack (flags_a 2: the blows without the class rule, animate and report 7, "ATTACKS", each blow
// with natural_attack_item, no range test). attack_count above 3 is proc_fatal(FATAL_PORT, 0,
// "combat_attack_member") before the slots (AD-12 (c)). On g_otc and g_rand. Original: OTC
// combat_attack_member (OVL10:0000)
void combat_attack_member(CHARACTER *attacker, FIGURE *target, ITEM *weapon,
                          FIGURE_POS *attacker_pos, FIGURE_POS *target_pos, ATTACK_RESULT *r)
{
    SJ_TRACE_FN();
    const char *fn = "combat_attack_member";
    int16_t slots = (int16_t)attacker->attack_count;
    if (slots > ATTACK_SLOTS) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    int16_t dx = act_abs16(act_s16((int32_t)attacker_pos->x - target_pos->x));
    int16_t dy = act_abs16(act_s16((int32_t)attacker_pos->y - target_pos->y));
    for (int16_t i = 0; i < slots; i++) {
        if (act_draw(100) > (int16_t)attacker->attacks[i].chance) {
            continue;
        }
        if ((attacker->attacks[i].flags_a & SLOT_WEAPON) != 0) {
            if (act_out_of_range(weapon, dx, dy)) {
                continue;
            }
            r->animate = 7;
            r->report = 7;
            if ((weapon->use & USE_MISSILE) == 0) {
                memcpy(r->verb, str_verb_swings, sizeof str_verb_swings);
            } else {
                memcpy(r->verb, str_verb_shoots, sizeof str_verb_shoots);
            }
            int16_t blows = act_blows(attacker, true, fn);
            for (int16_t b = 0; b < blows; b++) {
                act_blow(attacker, target, weapon, attacker_pos, target_pos, r, i, false);
            }
        }
        if ((attacker->attacks[i].flags_b & SLOT_MIND_BLAST) != 0) {
            act_mind_blast(attacker, target, fn);
        }
        if ((attacker->attacks[i].flags_a & SLOT_PARALYSE) != 0) {
            act_disable(target, COND_PARALYSED, 2, str_is_paralysed_fmt, str_squad_paralysed_fmt,
                        fn);
        }
        if ((attacker->attacks[i].flags_c & SLOT_CONFUSE) != 0) {
            act_disable(target, COND_CONFUSED, 3, str_is_confused_fmt, str_squad_confused_fmt, fn);
        }
        if ((attacker->attacks[i].flags_c & SLOT_FEAR) != 0) {
            if (act_out_of_range(weapon, dx, dy)) {
                continue;
            }
            act_disable(target, COND_AFRAID, 1, str_is_afraid_fmt, str_squad_afraid_fmt, fn);
        }
        if ((attacker->attacks[i].flags_a & SLOT_NATURAL) != 0) {
            int16_t blows = act_blows(attacker, false, fn);
            r->animate = 7;
            r->report = 7;
            memcpy(r->verb, str_verb_attacks, sizeof str_verb_attacks);
            for (int16_t b = 0; b < blows; b++) {
                act_blow(attacker, target, weapon, attacker_pos, target_pos, r, i, true);
            }
        }
    }
}

// ATTACK and the bump attack (CP_314 C-2, C-4, D-7; GD-1.0.1 §13 line 512): the order's figure
// (deck_order_figure: AD-12 (c)); member 0 read, combat_weapon_get (always 1: the original's "YOU
// HAVE NO WEAPON READY" is dead and dropped), freed; combat_target_select(2, the weapon's short
// range), 0 returning 0. Then, while members remain and the target figure has alive ones, each
// member read; with hp above 0, no disabling condition and combat_weapon_get(…, 1),
// combat_attack_member on the target; a member killed in its own attack (a fire shield) takes its
// level off its side's sum (16-bit), the death sound, alive and able - 1, unconscious + 1 when hp
// is above -10, "%s YOU ARE KILLED." (0Fh); the member written and its slot given the weapon's
// flags, quantity, charges and effects (not its id); each freed. attack_result_report, the target
// copy freed, 1. The killed member's name with no NUL is proc_fatal(FATAL_PORT, 0, "combat_attack")
// (AD-12 (c)). Original: OTC combat_attack (OVL10:0A9B)
int16_t combat_attack(void)
{
    SJ_TRACE_FN();
    const char *fn = "combat_attack";
    FIGURE *fig = deck_order_figure(&g_otc, fn);
    ITEM item;
    memset(&item, 0, sizeof item);
    COMBAT_ITEM *slot = NULL;
    CHARACTER *m0 = figure_member_read(&g_otc, fig, 0);
    (void)combat_weapon_get(fig, m0, &item, &slot, 0);
    mem_free(m0, NULL);
    CHARACTER *t = NULL;
    FIGURE *tfig = NULL;
    if (combat_target_select(MODE_OTHER_SIDE, item.range[0], &t, &tfig) == 0) {
        return 0;
    }
    ATTACK_RESULT r;
    memset(&r, 0, sizeof r);
    for (int16_t i = 0; i < (int16_t)fig->members && tfig->alive != 0; i++) {
        CHARACTER *c = figure_member_read(&g_otc, fig, i);
        if (c->hp > 0 && char_disabling_condition(c) == 0 &&
            combat_weapon_get(fig, c, &item, &slot, 1) != 0) {
            combat_attack_member(c, tfig, &item, g_otc.active_pos, &tfig->pos, &r);
            if (c->hp < 1) {
                if (fig->side == 0) {
                    g_otc.crew_levels = act_s16((int32_t)g_otc.crew_levels - c->level);
                } else {
                    g_otc.enemy_levels = act_s16((int32_t)g_otc.enemy_levels - c->level);
                }
                combat_death_sound(c);
                fig->alive = (uint8_t)(fig->alive - 1);
                fig->able = (uint8_t)(fig->able - 1);
                if (c->hp > HP_SLAIN) {
                    fig->unconscious = (uint8_t)(fig->unconscious + 1);
                }
                snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_you_are_killed_fmt,
                         act_name(c, fn));
                combat_message(g_sprintf_buf, COLOR_MESSAGE);
            }
            figure_member_write(&g_otc, c, fig, i);
            if (slot != NULL) {
                act_slot_copy(slot, &item, false);
            }
        }
        mem_free(c, NULL);
    }
    attack_result_report(&r, &item, fig, tfig);
    mem_free(t, NULL);
    return 1;
}

// TURN UNDEAD (CP_314 C-2, C-3, C-4, D-3, D-8; GD-1.0.1 PD-58, RL-5, §13 line 519): the turner,
// the first member of the order's figure with class_bits 1 or 2, or 8 above level 2 (the others
// freed); none: "ONLY CLERICS CAN TURN UNDEAD." (B0h) and 0. The row its level, a paladin's - 2.
// combat_target_select(2, 10): 0 still returns 1. Member 0 read; not undead (foe_bits 1 clear):
// "NO EFFECT!". Else the index row x 15 + its level (above 210 proc_fatal(FATAL_PORT, 0,
// "turn_undead") before either read: AD-12 (c)) into the turn and destroy tables
// (turn_undead_bytes), and r = rand x 20: r at or above destroy destroys the figure: GD-1.0.1
// PD-58, each member's own record gets hp -10 (the original's goes into the turner's copy, never
// written), then alive, able and unconscious 0 and "YOU DESTROY THE UNDEAD!"; else r at or above
// turn gives each member 32h for (uint8)(3d4 + round), "YOU TURN THE UNDEAD."; else "NO EFFECT!".
// Member 0's two reads the original leaks are freed. The target copy and the turner freed, 1. On
// g_otc and g_rand. Original: OTC turn_undead (OVL10:0D8A)
int16_t turn_undead(void)
{
    SJ_TRACE_FN();
    const char *fn = "turn_undead";
    FIGURE *fig = deck_order_figure(&g_otc, fn);
    CHARACTER *turner = NULL;
    for (int16_t i = 0; i < (int16_t)fig->members; i++) {
        CHARACTER *c = figure_member_read(&g_otc, fig, i);
        if (c->class_bits == CLASS_CLERIC || c->class_bits == CLASS_CLERIC_2 ||
            (c->class_bits == CLASS_PALADIN && c->level > 2)) {
            turner = c;
            break;
        }
        mem_free(c, NULL);
    }
    if (turner == NULL) {
        gui_message_box(str_only_clerics_turn, COLOR_BOX, 0, 0);
        return 0;
    }
    uint16_t row = turner->class_bits == CLASS_PALADIN ? (uint16_t)(turner->level - 2)
                                                       : (uint16_t)turner->level;
    CHARACTER *t = NULL;
    FIGURE *tfig = NULL;
    if (combat_target_select(MODE_OTHER_SIDE, TURN_RANGE, &t, &tfig) != 0) {
        CHARACTER *m0 = figure_member_read(&g_otc, tfig, 0);
        if (m0 == NULL || (m0->foe_bits & FOE_UNDEAD) == 0) {
            combat_message(str_no_effect, COLOR_MESSAGE);
            mem_free(m0, NULL);
        } else {
            uint32_t idx = (uint32_t)row * TURN_ROWS + m0->level;
            if (idx > TURN_INDEX_MAX) {
                proc_fatal(FATAL_PORT, 0, fn);
            }
            int16_t destroy = turn_undead_bytes[TURN_TABLE + idx];
            int16_t turn = turn_undead_bytes[idx];
            int16_t roll = act_draw(20);
            mem_free(m0, NULL);
            if (roll >= destroy) {
                for (int16_t i = 0; i < (int16_t)tfig->members; i++) {
                    CHARACTER *m = figure_member_read(&g_otc, tfig, i);
                    m->hp = HP_SLAIN; // GD-1.0.1 PD-58: the member's own record
                    figure_member_write(&g_otc, m, tfig, i);
                    mem_free(m, NULL);
                }
                tfig->able = 0;
                tfig->alive = 0;
                tfig->unconscious = 0;
                combat_message(str_destroy_undead, COLOR_MESSAGE);
            } else if (roll >= turn) {
                DICE dice = {4, 3, 0};
                for (int16_t i = 0; i < (int16_t)tfig->members; i++) {
                    CHARACTER *m = figure_member_read(&g_otc, tfig, i);
                    int16_t d = dice_roll(&g_rand, &dice);
                    char_condition_add(m, COND_TURNED,
                                       (uint8_t)((uint32_t)d + (uint32_t)g_otc.round));
                    figure_member_write(&g_otc, m, tfig, i);
                    mem_free(m, NULL);
                }
                combat_message(str_turn_undead, COLOR_MESSAGE);
            } else {
                combat_message(str_no_effect, COLOR_MESSAGE);
            }
        }
        mem_free(t, NULL);
    }
    mem_free(turner, NULL);
    return 1;
}

// HEAL (CP_314 C-2, C-4, D-9; GD-1.0.1 PD-59, §13 line 503): combat_target_select(5, 1); a nonzero
// result runs the rest and is returned in every case. LAY ON HANDS: an active paladin (class_bits
// 8) with identify_used below 2 (signed) who answers "LAY ON HANDS?" (B0h) yes: identify_used + 1,
// the active written as the order figure's member 0 through deck_member_write_merged against
// active_base (GD-1.0.1 PD-59, OVL10:1181; AD-9); each target member with hp above -10 gets 33h
// for 0 and hp + level x 2 (16-bit), at most hp_max; brought from below 1 to above 0: alive and
// able + 1, unconscious - 1 (8-bit); written; every member freed; "YOU RENDER AID AND LAY ON
// HANDS.". Otherwise every member gets 33h, is written and freed, "YOU RENDER AID.". The target
// copy freed. The order's figure through deck_order_figure (AD-12 (c)). Original: OTC combat_heal
// (OVL10:10D9)
int16_t combat_heal(void)
{
    SJ_TRACE_FN();
    CHARACTER *t = NULL;
    FIGURE *tfig = NULL;
    int16_t result = combat_target_select(MODE_HEAL, HEAL_RANGE, &t, &tfig);
    if (result == 0) {
        return result;
    }
    bool plain = true;
    CHARACTER *a = g_otc.active;
    if (a->class_bits == CLASS_PALADIN && a->identify_used < 2 &&
        gui_confirm_box(str_lay_on_hands, COLOR_BOX) != 0) {
        plain = false;
        FIGURE *order = deck_order_figure(&g_otc, "combat_heal");
        a->identify_used = act_s16((int32_t)a->identify_used + 1);
        deck_member_write_merged(&g_otc, a, &g_otc.active_base, order, 0); // GD-1.0.1 PD-59
        for (int16_t i = 0; i < (int16_t)tfig->members; i++) {
            CHARACTER *m = figure_member_read(&g_otc, tfig, i);
            if (m->hp > HP_SLAIN) {
                int16_t old = m->hp;
                char_condition_add(m, COND_AID, 0);
                m->hp = act_s16((int32_t)m->hp + (int32_t)g_otc.active->level * 2);
                if (m->hp_max < m->hp) {
                    m->hp = m->hp_max;
                }
                if (old < 1 && m->hp > 0) {
                    tfig->alive = (uint8_t)(tfig->alive + 1);
                    tfig->able = (uint8_t)(tfig->able + 1);
                    tfig->unconscious = (uint8_t)(tfig->unconscious - 1);
                }
                figure_member_write(&g_otc, m, tfig, i);
            }
            mem_free(m, NULL);
        }
        combat_message(str_render_aid_lay_on_hands, COLOR_MESSAGE);
    }
    if (plain) {
        for (int16_t i = 0; i < (int16_t)tfig->members; i++) {
            CHARACTER *m = figure_member_read(&g_otc, tfig, i);
            char_condition_add(m, COND_AID, 0);
            figure_member_write(&g_otc, m, tfig, i);
            mem_free(m, NULL);
        }
        combat_message(str_render_aid, COLOR_MESSAGE);
    }
    mem_free(t, NULL);
    return result;
}

// The walk panel's HEAL (CP_314 C-2, D-10): BOARD.CRW from 0, each of crew_count records sought (i
// x 20Ch, 32-bit) and read through one record buffer zeroed at the start and C4's codec, so a short
// read keeps the last record's bytes (CP_302 D-8's rule); 0 >= hp > -10 gets 33h for 0, any other
// hp loses 33h; sought again and written. Then "AID IS RENDERED UNTO ALL YOUR CREW." (0Fh).
// Original: OTC walk_render_aid (OVL10:1307)
void walk_render_aid(void)
{
    SJ_TRACE_FN();
    FILEOBJ *f = g_otc.board_file;
    uint8_t rec[CHARACTER_SIZE];
    memset(rec, 0, sizeof rec);
    CHARACTER c;
    (void)file_seek(f, 0, 0);
    for (int16_t i = 0; i < g_otc.crew_count; i++) {
        (void)file_seek(f, (int32_t)i * CHARACTER_SIZE, 0);
        (void)file_read(f, rec, CHARACTER_SIZE);
        world_character_read(rec, &c);
        if (c.hp < 1 && c.hp > HP_SLAIN) {
            char_condition_add(&c, COND_AID, 0);
        } else {
            char_condition_clear(&c, COND_AID);
        }
        world_character_write(&c, rec);
        (void)file_seek(f, (int32_t)i * CHARACTER_SIZE, 0);
        (void)file_write(f, rec, CHARACTER_SIZE);
    }
    combat_message(str_aid_rendered_all, COLOR_MESSAGE);
}

// ------------------------------------------------------------------------------ VIEW and QUICK

// The officer's path of VIEW (CP_314 C-2, C-4, D-11; TA-1.0.1.10 AD-12 #303's line, AD-13): t's
// item block (crew_items[first]; NULL lists or first at or past crew_count proc_fatal(FATAL_PORT,
// 0, "combat_view_control"): AD-12 (c)). Pass 1: DEFAULT.PIM ("r"; none error_exit(36Fh)) from
// (id x 16 - 16) x 88h (16-bit, then 32), 16 records each sought and read through one buffer zeroed
// once and C4's item codec; a record with a nonzero id takes the next entry's id, flags, quantity,
// charges and effects and is written back. The sheet: colours B0h/B7h/BFh, char_sheet_screen(B5h,
// 0, t, 18h for the order's figure, else 0Ch, B0h), colours 30h/34h/3Dh. Pass 2 (none
// error_exit(396h)): one seek, 16 reads, each nonzero record into the next entry; the entries past
// the last stay. Then t written as member 0, and combat_turn_begin for the order's figure (GD-1.0.1
// §13 line 516: the moves refilled).
static void view_officer(FIGURE *tfig, CHARACTER *t)
{
    const char *fn = "combat_view_control";
    if (g_otc.crew_items == NULL || tfig->first >= g_otc.crew_count) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    uint8_t buf[ITEM_SIZE];
    memset(buf, 0, sizeof buf);
    ITEM item;
    int32_t start = (int32_t)act_s16((int32_t)t->id * PIM_RECORDS - PIM_RECORDS) * ITEM_SIZE;
    COMBAT_ITEM *entry = g_otc.crew_items[tfig->first];
    FILEOBJ *f = file_open(str_view_default_pim, str_view_mode_r);
    if (f == NULL) {
        error_exit(ERROR_VIEW_PIM);
    }
    int32_t offset = start;
    for (int16_t i = 0; i < PIM_RECORDS; i++) {
        (void)file_seek(f, offset, 0);
        (void)file_read(f, buf, ITEM_SIZE);
        world_item_read(buf, &item);
        if (item.id != 0) {
            item.id = entry->id;
            item.flags = entry->flags;
            item.quantity = entry->quantity;
            item.charges = entry->charges;
            memcpy(item.effects, entry->effects, sizeof item.effects);
            world_item_write(&item, buf);
            (void)file_seek(f, offset, 0);
            (void)file_write(f, buf, ITEM_SIZE);
            entry++;
        }
        offset += ITEM_SIZE;
    }
    file_close(f);
    int16_t flags =
        tfig->first == deck_order_figure(&g_otc, fn)->first ? SHEET_ACTIVE : SHEET_OTHER;
    gui_set_colors(GUI_LIGHT, GUI_FACE, GUI_DARK);
    (void)char_sheet_screen(SHEET_X, 0, t, flags, COLOR_BOX);
    gui_set_colors(GUI_LIGHT_OTC, GUI_FACE_OTC, GUI_DARK_OTC);
    entry = g_otc.crew_items[tfig->first];
    f = file_open(str_view_default_pim, str_view_mode_r);
    if (f == NULL) {
        error_exit(ERROR_VIEW_PIM_2);
    }
    (void)file_seek(f, start, 0);
    for (int16_t i = 0; i < PIM_RECORDS; i++) {
        (void)file_read(f, buf, ITEM_SIZE);
        world_item_read(buf, &item);
        if (item.id != 0) {
            entry->id = item.id;
            entry->flags = item.flags;
            entry->quantity = item.quantity;
            entry->charges = item.charges;
            memcpy(entry->effects, item.effects, sizeof entry->effects);
            entry++;
        }
    }
    file_close(f);
    figure_member_write(&g_otc, t, tfig, 0);
    // The order's figure again after the sheet, the original's pointer taken before it: the sheet
    // changes no order, so both reads agree in play (CP_314 D-11).
    if (tfig->first == deck_order_figure(&g_otc, fn)->first) {
        combat_turn_begin();
    }
}

// QUICK on a figure of ours (CP_314 C-2, D-11): colours B0h/B7h/BFh, "MAKE %s UNDER %s CONTROL."
// with t's name and "COMPUTER" (ai 0) or "YOUR" in a confirm box (B0h); yes: v = (ai == 0), t
// freed, each member's ai v, written, freed, then the order's figure re-read as the active
// (combat_active_read); colours 30h/34h/3Dh either way. Returns t, or NULL once freed.
static CHARACTER *view_quick(FIGURE *tfig, CHARACTER *t, const char *fn)
{
    gui_set_colors(GUI_LIGHT, GUI_FACE, GUI_DARK);
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_make_under_control_fmt, act_name(t, fn),
             t->ai == 0 ? str_control_computer : str_control_your);
    if (gui_confirm_box(g_sprintf_buf, COLOR_BOX) != 0) {
        uint8_t ai = t->ai == 0 ? 1 : 0;
        mem_free(t, NULL);
        t = NULL;
        for (int16_t i = 0; i < (int16_t)tfig->members; i++) {
            CHARACTER *m = figure_member_read(&g_otc, tfig, i);
            m->ai = ai;
            figure_member_write(&g_otc, m, tfig, i);
            mem_free(m, NULL);
        }
        (void)combat_active_read(&g_otc, deck_order_figure(&g_otc, fn));
    }
    gui_set_colors(GUI_LIGHT_OTC, GUI_FACE_OTC, GUI_DARK_OTC);
    return t;
}

// VIEW (mode 0) and QUICK (mode 2) (CP_314 C-2, C-4, D-11; GD-1.0.1 PD-89; TA-1.0.1.10 §4.6, §4.7,
// AD-18): combat_target_select(mode 1: 0, else 4, the active's move) until it gives 0, the target
// copy freed each time. VIEW on a figure of ours: GD-1.0.1 PD-89 (AD-18), the officer's path
// (view_officer) for members below 2 and first below officer_count only; every other figure of
// ours, a lone sailor's among them, takes the squad box (squad_status_screen), so neither
// DEFAULT.PIM, his item block, the sheet nor combat_turn_begin is reached and his moves stay as
// spent. Either path then the dispatch reset, the colours 30h/34h/3Dh and the panel drawn under a
// hidden cursor. VIEW on theirs: enemy_figure_info. QUICK on ours: view_quick; mode 1, and QUICK on
// theirs: nothing. Original: OTC combat_view_control (OVL10:13FD)
void combat_view_control(int16_t mode)
{
    SJ_TRACE_FN();
    const char *fn = "combat_view_control";
    int16_t result;
    do {
        CHARACTER *t = NULL;
        FIGURE *tfig = NULL;
        result = combat_target_select(mode == VIEW_MODE_ANY ? MODE_AREA : MODE_VIEW,
                                      (int16_t)g_otc.active->move, &t, &tfig);
        if (result == 0) {
            break;
        }
        if (mode == 0) {
            if (tfig->side == 0) {
                if (tfig->members < 2 && (int16_t)tfig->first < g_otc.officer_count) {
                    view_officer(tfig, t); // GD-1.0.1 PD-89
                } else {
                    squad_status_screen(tfig);
                }
                (void)gui_dispatch(g_otc.main_buttons, NULL, NULL, -1);
                mouse_hide();
                gui_set_colors(GUI_LIGHT_OTC, GUI_FACE_OTC, GUI_DARK_OTC);
                deck_combat_panel_draw(g_otc.main_buttons);
                mouse_show();
            } else {
                enemy_figure_info(t, tfig);
            }
        } else if (mode == VIEW_QUICK && tfig->side == 0) {
            t = view_quick(tfig, t, fn);
        }
        mem_free(t, NULL);
    } while (result != 0);
}

// ------------------------------------------------------------------------------ the saves and USE

// The targeting mode of an item by use (CP_314 C-2): 4 (a friend) 3, 8 (an enemy) 2, 10h (either)
// 1, 2 (an area) 0, else 4. Original: OTC item_target_mode (OVL10:190D)
int16_t item_target_mode(ITEM *item)
{
    SJ_TRACE_FN();
    if ((item->use & USE_FRIEND) != 0) {
        return MODE_OWN_SIDE;
    }
    if ((item->use & USE_ENEMY) != 0) {
        return MODE_OTHER_SIDE;
    }
    if ((item->use & USE_EITHER) != 0) {
        return MODE_EITHER;
    }
    if ((item->use & USE_AREA) != 0) {
        return MODE_AREA;
    }
    return MODE_VIEW;
}

// The saving-throw number of a class group and category (CP_314 C-2, C-4, D-4; GD-1.0.1 PD-27,
// PD-90; TA-1.0.1.10 §4.7, AD-18): base - floor(level x k / 4096) (LXMUL, then LXRSH's arithmetic
// shift) from save_bases, whose group 3 category 4 is GD-1.0.1 PD-27's and whose category 1 is
// GD-1.0.1 PD-90's in every group. A (uint16) group of 4 or more or category of 5 or more, which no
// caller passes, is proc_fatal(FATAL_PORT, 0, "save_number_base") (AD-12 (c)). Original: OTC
// save_number_base (OVL10:1950)
int16_t save_number_base(int16_t level, int16_t class_group, int16_t category)
{
    SJ_TRACE_FN();
    if ((uint16_t)class_group >= SAVE_GROUPS || (uint16_t)category >= SAVE_CATEGORIES) {
        proc_fatal(FATAL_PORT, 0, "save_number_base");
    }
    const SaveBase *b = &save_bases[class_group][category];
    return act_s16((int32_t)b->base - act_floor12((int32_t)level * b->k));
}

// The number c's save must beat: the caller fails it on a draw below it (CP_314 C-2, D-5): the
// class group (0 for race 6 or class_bits 0; 2 for 1 or 2; 1 for 20h; 3 for 40h; else 0), then
// save_number_base(level, group, category); by (uint16) kind: 0 -3 with 2Ch, -2 with 19h, 0 with
// immunity 80h; 1 0 with 400h; 4 0 with 800h; 5 -3 with 2Bh, -2 with 1Ah, 0 with 100h; 7 0 with
// 4000h; then - save_bonus[category] (16-bit); category 4 with spell_level below 4 and condition
// 20h, 0. Original: OTC char_save_number (OVL10:1CD9)
int16_t char_save_number(CHARACTER *c, int16_t category, int16_t kind, int16_t spell_level)
{
    SJ_TRACE_FN();
    int16_t group = 0;
    if (c->race != RACE_MONSTER && c->class_bits != 0) {
        switch (c->class_bits) {
        case CLASS_CLERIC:
        case CLASS_CLERIC_2:
            group = 2;
            break;
        case CLASS_MAGE:
            group = 1;
            break;
        case CLASS_THIEF:
            group = 3;
            break;
        default:
            group = 0;
            break;
        }
    }
    int16_t n = save_number_base((int16_t)c->level, group, category);
    switch ((uint16_t)kind) {
    case 0:
        if (char_has_condition(c, COND_SAVE_K0_MINUS3) != 0) {
            n = act_s16((int32_t)n - 3);
        }
        if (char_has_condition(c, COND_SAVE_K0_MINUS2) != 0) {
            n = act_s16((int32_t)n - 2);
        }
        if ((c->immunity & IMMUNE_KIND_0) != 0) {
            n = 0;
        }
        break;
    case 1:
        if ((c->immunity & IMMUNE_KIND_1) != 0) {
            n = 0;
        }
        break;
    case 4:
        if ((c->immunity & IMMUNE_KIND_4) != 0) {
            n = 0;
        }
        break;
    case 5:
        if (char_has_condition(c, COND_SAVE_K5_MINUS3) != 0) {
            n = act_s16((int32_t)n - 3);
        }
        if (char_has_condition(c, COND_SAVE_K5_MINUS2) != 0) {
            n = act_s16((int32_t)n - 2);
        }
        if ((c->immunity & IMMUNE_KIND_5) != 0) {
            n = 0;
        }
        break;
    case 7:
        if ((c->immunity & IMMUNE_KIND_7) != 0) {
            n = 0;
        }
        break;
    default:
        break;
    }
    n = act_s16((int32_t)n - c->save_bonus[category]);
    if (category == 4 && spell_level < 4 && char_has_condition(c, COND_MINOR_GLOBE) != 0) {
        n = 0;
    }
    return n;
}

// [DR-1.0.1 #317] USE (CP_314 C-2, C-4, D-12, D-13; CP_317 D-13; GD-1.0.1 PD-39, PD-59, §13 lines
// 503, 517): the order's figure (deck_order_figure: AD-12 (c)) and the active at entry (the user);
// the item zeroed and the slot NULL before combat_item_choose, which reads each scanned item into
// it (TA-1.0.1.10 §4.7, amended by #330; AD-20). A dwarf (race 5) whose item, as the chooser left
// it, is neither 0Ah nor 9: a draw rand x 100 below 20 makes the result 1, and for the player's (ai
// 0) "THE %s FAILS TO WORK." (B0h), before the result is tested (line 517); GD-1.0.1 PD-39: the
// name (flags 1) or the generic name only when the chooser returned 0, an item chosen, else "".
// Result 0: combat_target_select(item_target_mode, the item's short range), 0 returning 0; sound
// 1Ah with the sound on; GD-1.0.1 PD-59: the user written as member 0 through
// deck_member_write_merged against active_base before and after item_effects_apply (OVL10:1FB9,
// 1FF9; AD-9); the slot given the item's id, flags, quantity, charges and effects (a NULL slot
// proc_fatal(FATAL_PORT, 0, "item_use") before: AD-12 (c)); the target copy freed; 1. Result 2:
// "YOU HAVE NO USABLE ITEMS." (B0h), 0. Any other: the panel drawn (30h/34h/3Dh) under a hidden
// cursor, 0. An item name with no NUL is proc_fatal(FATAL_PORT, 0, "item_use"). Original: OTC
// item_use (OVL10:1E7B)
int16_t item_use(void)
{
    SJ_TRACE_FN();
    const char *fn = "item_use";
    FIGURE *fig = deck_order_figure(&g_otc, fn);
    CHARACTER *user = g_otc.active;
    ITEM item;
    memset(&item, 0, sizeof item); // GD-1.0.1 PD-39
    COMBAT_ITEM *slot = NULL;
    // [DR-1.0.1 #317] The chooser's own result, which GD-1.0.1 PD-39's name tests (CP_317 D-13).
    int16_t chosen = combat_item_choose(fig, g_otc.active, &item, &slot);
    int16_t result = chosen;
    if (g_otc.active->race == RACE_DWARF && item.type != TYPE_WEAPON && item.type != TYPE_ARMOUR &&
        act_draw(100) < DWARF_FAILS) {
        result = 1;
        if (g_otc.active->ai == 0) {
            const char *name = "";
            if (chosen == 0) { // GD-1.0.1 PD-39
                name = (item.flags & ITEM_NAMED) != 0
                           ? act_item_name(item.name, sizeof item.name, fn)
                           : act_item_name(item.generic_name, sizeof item.generic_name, fn);
            }
            snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_fails_to_work_fmt, name);
            gui_message_box(g_sprintf_buf, COLOR_BOX, 0, 0);
        }
    }
    if (result == 0) {
        CHARACTER *t = NULL;
        FIGURE *tfig = NULL;
        if (combat_target_select(item_target_mode(&item), item.range[0], &t, &tfig) == 0) {
            return 0;
        }
        if (g_prefs.sound != 0) {
            mel_sound_play(SOUND_USE, SOUND_VOLUME, SOUND_PAN);
        }
        deck_member_write_merged(&g_otc, user, &g_otc.active_base, fig, 0); // GD-1.0.1 PD-59
        item_effects_apply(user, t, tfig, &item, g_otc.active_pos, 0);
        deck_member_write_merged(&g_otc, user, &g_otc.active_base, fig, 0); // GD-1.0.1 PD-59
        if (slot == NULL) {
            proc_fatal(FATAL_PORT, 0, fn);
        }
        act_slot_copy(slot, &item, true);
        mem_free(t, NULL);
        return 1;
    }
    if (result == 2) {
        gui_message_box(str_no_usable_items, COLOR_BOX, 0, 0);
    } else {
        mouse_hide();
        gui_set_colors(GUI_LIGHT_OTC, GUI_FACE_OTC, GUI_DARK_OTC);
        deck_combat_panel_draw(g_otc.main_buttons);
        mouse_show();
    }
    return 0;
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
