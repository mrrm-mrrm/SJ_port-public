// [DR-1.0.1 #317] game/deck's OVL09 and OVL18 (TA-1.0.1.10 §4.1, §4.2, §4.8, §4.11, AD-4, AD-9,
// AD-12, AD-19, AD-20; GD-1.0.1 RL-1, RL-4, PD-17, PD-28, PD-29, PD-59, PD-63, §13; coding plan
// CP_317 C-2 to C-7, D-1 to D-4, D-10): the spells' and items' effects, spell_effect_apply and
// item_effects_apply (SJ_decomp src/otc/OVL09.c, OVL18.c; docs/game/otc-spells.md "The effects",
// "The driver", "The spells", "Quirks", "Quirks (P5.67)"), as the originals in their offset order,
// with the table and strings they read. Draws are the original's, on g_rand, in its order.
#include "game/deck/deck.h"
#include "deck_internal.h"

#include "audio/audio.h"
#include "engine/draw/draw.h"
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

// The original's constants (CP_317 C-2, D-1): the effect numbers, the conditions, the map
// effects, the cells' flags, the creature and race tests, the projectile kinds, the sounds, the
// colours and the error codes.
enum {
    EF_LIGHT_POTION = 0x01,
    EF_FIREBALL = 0x02,
    EF_LIGHTNING = 0x03,
    EF_MAGIC_MISSILE = 0x04,
    EF_INVISIBILITY = 0x06,
    EF_ICE_STORM = 0x08,
    EF_SLOW = 0x0D,
    EF_HASTE = 0x0E,
    EF_HOLD_PERSON = 0x0F,
    EF_CHARM_PERSON = 0x10,
    EF_NEUTRALIZE_POISON = 0x14,
    EF_SLOW_POISON = 0x15,
    EF_RESIST_FIRE = 0x1E,
    EF_RESIST_COLD = 0x1F,
    EF_CONFUSION = 0x27,
    EF_POISON = 0x2A,
    EF_SCARE = 0x2D,
    EF_DETECT_MAGIC = 0x2E,
    EF_FIND_TRAPS = 0x2F,
    EF_STRENGTH = 0x34,
    EF_SUMMON_FIRST = 0x42,
    EF_SUMMON_LAST = 0x49,
    EF_KNOCK = 0x4A,
    EF_BLESS = 0x4B,
    EF_CURE_LIGHT = 0x4C,
    EF_CAUSE_LIGHT = 0x4D,
    EF_PROT_EVIL = 0x4E,
    EF_PROT_GOOD = 0x4F,
    EF_SILENCE = 0x50,
    EF_SNAKE_CHARM = 0x51,
    EF_SPIRITUAL_HAMMER = 0x52,
    EF_CURE_BLINDNESS = 0x53,
    EF_BLINDNESS = 0x54,
    EF_CURE_DISEASE = 0x55,
    EF_CAUSE_DISEASE = 0x56,
    EF_DISPEL_MAGIC = 0x57,
    EF_PRAYER = 0x58,
    EF_REMOVE_CURSE = 0x59,
    EF_BESTOW_CURSE = 0x5A,
    EF_REMOVE_PARALYSIS = 0x5B,
    EF_CURE_SERIOUS = 0x5C,
    EF_CAUSE_SERIOUS = 0x5D,
    EF_PROT_EVIL_10 = 0x5E,
    EF_PROT_GOOD_10 = 0x5F,
    EF_STICKS_TO_SNAKES = 0x60,
    EF_CURE_CRITICAL = 0x61,
    EF_CAUSE_CRITICAL = 0x62,
    EF_DISPEL_EVIL = 0x63,
    EF_FLAME_STRIKE = 0x64,
    EF_RAISE_DEAD = 0x65,
    EF_SLAY_LIVING = 0x66,
    EF_SPARK = 0x67,
    EF_ENLARGE = 0x68,
    EF_REDUCE = 0x69,
    EF_FRIENDS = 0x6A,
    EF_READ_MAGIC = 0x6B,
    EF_SHIELD = 0x6C,
    EF_SHOCKING_GRASP = 0x6D,
    EF_SLEEP = 0x6E,
    EF_ARMOUR = 0x6F,
    EF_CHILL_TOUCH = 0x70,
    EF_COLOR_SPRAY = 0x71,
    EF_DETECT_UNDEAD = 0x72,
    EF_IDENTIFY = 0x73,
    EF_SPOOK = 0x74,
    EF_DETECT_INVISIBILITY = 0x75,
    EF_MIRROR_IMAGE = 0x76,
    EF_RAY = 0x77,
    EF_STINKING_CLOUD = 0x78,
    EF_BLUR = 0x79,
    EF_KNOW_ALIGNMENT = 0x7A,
    EF_MELF = 0x7B,
    EF_BLINK = 0x7C,
    EF_INVISIBILITY_10 = 0x7D,
    EF_PROT_MISSILES = 0x7E,
    EF_GUST = 0x7F,
    EF_HOLD_UNDEAD = 0x80,
    EF_VAMPIRIC_TOUCH = 0x81,
    EF_CHARM_MONSTER = 0x82,
    EF_DIMENSION_DOOR = 0x83,
    EF_FEAR = 0x84,
    EF_FIRE_SHIELD_HEAT = 0x85,
    EF_FUMBLE = 0x86,
    EF_MINOR_GLOBE = 0x88,
    EF_PHANTASMAL_KILLER = 0x89,
    EF_STONESKIN = 0x8A,
    EF_CLOUD_KILL = 0x8B,
    EF_FEEBLE_MIND = 0x8C,
    EF_CHAOS = 0x8D,
    EF_DETECT_EVIL = 0x8E,
    EF_DETECT_GOOD = 0x8F,
    EF_CONE_OF_COLD = 0x90,
    EF_HOLD_MONSTER = 0x91,
    EF_CURSE = 0x92,
    EF_HAMMER_STRIKE = 0x93,
    EF_FIRE_SHIELD_COLD = 0x94,
    COND_BLINDED = 0x01,
    COND_CHARMED = 0x02,
    COND_POISONED = 0x04,
    COND_DISEASED = 0x05,
    COND_INVISIBLE = 0x06,
    COND_AFRAID = 0x08,
    COND_ARMOUR = 0x09,
    COND_ASLEEP = 0x0A,
    COND_BLESS = 0x0B,
    COND_BLUR = 0x0C,
    COND_CONFUSED = 0x0D,
    COND_CURSE = 0x0E,
    COND_BESTOW_CURSE = 0x0F,
    COND_CURSE_10H = 0x10,
    COND_DETECT_GOOD = 0x11,
    COND_DETECT_EVIL = 0x12,
    COND_DETECT_MAGIC = 0x13,
    COND_FIND_TRAPS = 0x14,
    COND_DETECT_UNDEAD = 0x15,
    COND_ENLARGED = 0x16,
    COND_FEEBLE_MIND = 0x17,
    COND_ENFEEBLED = 0x18,
    COND_FIRE_SHIELD_COLD = 0x19,
    COND_FIRE_SHIELD_HEAT = 0x1A,
    COND_FRIENDS = 0x1B,
    COND_HASTE = 0x1D,
    COND_HELD = 0x1E,
    COND_STUNNED = 0x1F,
    COND_MINOR_GLOBE = 0x20,
    COND_PARALYSED = 0x22,
    COND_SLOW_POISON = 0x23,
    COND_PRAYER_FOE = 0x24,
    COND_PROT_MISSILES = 0x25,
    COND_PROT_EVIL = 0x26,
    COND_VAMPIRIC_TOUCH = 0x27,
    COND_PROT_GOOD = 0x28,
    COND_PRAYER_OWN = 0x29,
    COND_REDUCED = 0x2A,
    COND_RESIST_COLD = 0x2B,
    COND_RESIST_FIRE = 0x2C,
    COND_SLOW = 0x30,
    COND_STRENGTH = 0x31,
    COND_BLINK = 0x34,
    COND_STONESKIN = 0x35,
    COND_DETECT_INVISIBILITY = 0x36,
    COND_SHIELD = 0x37,
    COND_CHILL_TOUCH = 0x38,
    COND_MIRROR_IMAGE = 0x3B,
    COND_SNAKES = 0x3C,
    COND_HAMMER = 0x3D,
    COND_GRASP = 0x3E,
    MAP_SILENCE = 0x2F,
    MAP_CLOUD = 0x39,
    MAP_GAS = 0x3A,
    CELL_DOOR = 0x02,
    CELL_VISIBLE = 0x04,
    CELL_LOCKED = 0x10,
    FIG_INVISIBLE = 0x01,
    FIG_FIRE_SHIELD = 0x02,
    FOE_DISPELLABLE = 0x02,
    FOE_SNAKE_CHARMABLE = 0x200,
    CREATURE_UNDEAD = 0x200,
    CREATURE_400H = 0x400,
    IMMUNE_MIND = 0x4000,
    RACE_HALF_ELF = 2,
    RACE_ELF = 4,
    RACE_MONSTER = 6,
    SAVE_ELF = 0x13,
    SAVE_HALF_ELF_CAP = 0x0E,
    CLASS_CLERIC = 0x01,
    CLASS_MAGE = 0x20,
    AB_STR = 0,
    AB_INT = 1,
    AB_CON = 3,
    AB_CHA = 4,
    AB_DEX = 5,
    STR_MAX = 0x12,
    DEX_TABLE_TOP = 18,
    ARMOUR_BASE = 4,
    SLOT_ONCE = 0x08,
    SLOT_APPLIED = 0x80,
    SLOT_CHARGE_1 = 0x01,
    SLOT_CHARGE_2 = 0x02,
    SLOT_CHARGES = 0x03,
    CHARGES_WRAPPED = 0x7D,
    TRAIT_SELF_DESTRUCT = 0x20,
    EFFECT_SLOTS = 5,
    HP_SLAIN = -10,
    PROJ_MISSILE = 1,
    PROJ_FIREBALL = 2,
    PROJ_SPARK = 5,
    PROJ_6 = 6,
    PROJ_7 = 7,
    PROJ_8 = 8,
    PROJ_9 = 9,
    PROJ_FLAME = 0x0A,
    PROJ_ICE = 0x0B,
    PROJ_HAMMER = 0x0C,
    SOUND_17H = 0x17,
    SOUND_18H = 0x18,
    SOUND_19H = 0x19,
    SOUND_1AH = 0x1A,
    SOUND_1BH = 0x1B,
    SOUND_VOLUME = 6000,
    SOUND_PAN = 6001,
    COLOR_MESSAGE = 0x0F,
    COLOR_SELF_DESTRUCT = 4,
    MR_DIE = 100,
    SAVE_DIE = 20,
    DISPEL_DIE = 100,
    DISPEL_CHANCE = 60,
    ERROR_FIREBALL = 0x71,
    ERROR_SILENCE = 0xAA,
    ERROR_GUST = 0xE6,
    ERROR_DISPEL = 0x129,
    ERROR_ICE_STORM = 0x162,
    ERROR_KNOCK = 0x3A2,
    ERROR_INVISIBILITY_10 = 0x147,
    ERROR_PRAYER = 1000,
    PRAYER_COLS = 7,
    PRAYER_ROWS = 6,
};

// ------------------------------------------------------------------------------ OVL09's data

// g_spell_dex_ac_adjust: ARMOUR's DEX table (the original's stack copy is unobservable: CP_317
// D-2).
static const int8_t g_spell_dex_ac_adjust[19] = {0, -5, -5, -4, -3, -2, -1, 0, 0, 0,
                                                 0, 0,  0,  0,  1,  2,  3,  4, 4}; /* 0F1A */
static const char str_spell_state_uneffected[] = "UNEFFECTED";                     /* 0F2D */
static const char str_spell_read_magic_ni[] = "READ MAGIC NOT IMPLEMENTED";        /* 0F38 */
static const char str_spell_identify_ni[] = "IDENTIFY NOT IMPLEMENTED";            /* 0F53 */
static const char str_spell_summon_ni[] = "SUMMON MONSTER NEVER IMPLEMENTED";      /* 0F6C */
static const char str_msh_fireball[] = "fireball";                                 /* 0F8D */
static const char str_msh_praystrm[] = "praystrm";                                 /* 0F96 */
static const char str_spell_the_area[] = "THE AREA";                               /* 0F9F */
static const char str_spell_state_silent[] = "SILENT";                             /* 0FA8 */
static const char str_msh_icestrm[] = "icestrm";                                   /* 0FAF */
static const char str_spell_state_charmed[] = "CHARMED";                           /* 0FB7 */
static const char str_spell_state_asleep[] = "ASLEEP";                             /* 0FBF */
static const char str_spell_state_un_reduced[] = "UN-REDUCED";   /* 0FC6; "REDUCED" at + 3 */
static const char str_spell_state_enlarged[] = "ENLARGED";       /* 0FD1 */
static const char str_spell_state_un_enlarged[] = "UN-ENLARGED"; /* 0FDA */
static const char str_spell_state_friendly[] = "FRIENDLY";       /* 0FE6 */
static const char str_spell_magic_shield_fmt[] = "%s IS PROTECTED BY MAGIC SHIELD."; /* 0FEF */
static const char str_spell_state_mirrored[] = "MIRRORED";                           /* 1010 */
static const char str_spell_the_s_is_s_fmt[] = "The %s is %s.";                      /* 1019 */
static const char str_spell_state_chilled[] = "CHILLED";                             /* 1027 */
static const char str_spell_state_enfeebled[] = "ENFEEBLED";                         /* 102F */
static const char str_spell_state_stronger[] = "STRONGER";                           /* 1039 */
static const char str_spell_state_blinded[] = "BLINDED";                             /* 1042 */
static const char str_spell_state_afraid[] = "AFRAID";                               /* 104A */
static const char str_spell_is_state_fmt[] = "%s IS %s.";                            /* 1051 */

// ------------------------------------------------------------------------------ OVL18's data

static const char str_effect_state_uneffected[] = "UNEFFECTED";                        /* 1B22 */
static const char str_effect_use_hand[] = "USE HAND";                                  /* 1B2D */
static const char str_effect_unaffected_fmt[] = "THE %s IS UNAFFECTED.";               /* 1B36 */
static char str_effect_hammer_misses[] = "THE HAMMER MISSES.";                         /* 1B4C */
static const char str_effect_state_slain[] = "SLAIN";                                  /* 1B5F */
static const char str_effect_state_disspelled[] = "DISSPELLED";                        /* 1B65 */
static char str_effect_spell_remains[] = "YOU MISS, BUT THE SPELL REMAINS IN EFFECT."; /* 1B70 */
static const char str_effect_state_un_slowed[] = "UN-SLOWED";           /* 1B9B; "SLOWED" at + 3 */
static const char str_effect_state_hasted[] = "HASTED";                 /* 1BA5 */
static const char str_effect_state_un_hasted[] = "UN-HASTED";           /* 1BAC */
static const char str_effect_msh_praystrm[] = "praystrm";               /* 1BB6 */
static const char str_effect_state_held[] = "HELD";                     /* 1BBF */
static const char str_effect_state_charmed[] = "CHARMED";               /* 1BC4 */
static const char str_effect_state_confused[] = "CONFUSED";             /* 1BCC */
static const char str_effect_state_afraid[] = "AFRAID";                 /* 1BD5 */
static const char str_effect_state_clumsy[] = "CLUMSY";                 /* 1BDC */
static const char str_effect_state_cursed[] = "CURSED";                 /* 1BE3 */
static const char str_effect_state_enfeebled[] = "ENFEEBLED";           /* 1BEA */
static const char str_effect_state_less_ill[] = "LESS ILL";             /* 1BF4 */
static const char str_effect_state_cured[] = "CURED";                   /* 1BFD */
static const char str_effect_state_blinded[] = "BLINDED";               /* 1C03 */
static const char str_effect_state_feels_less_ill[] = "FEELS LESS ILL"; /* 1C0B */
static const char str_effect_state_diseased[] = "DISEASED";             /* 1C1A */
static const char str_effect_state_poisoned[] = "POISONED";             /* 1C23 */
static const char str_effect_state_missed[] = "MISSED";                 /* 1C2C */
static const char str_effect_raised_fmt[] = "%s RAISED!";               /* 1C33 */
static const char str_effect_turns_to_dust_fmt[] = "%s TURNS TO DUST";  /* 1C3E */
static const char str_effect_is_slain_fmt[] = "%s IS SLAIN!";           /* 1C4F */
// Non-static in the original (CODE_0C5E and CODE_1085 name it too), but no ported game/deck file
// prints it (CP_317 C-2).
static const char str_effect_takes_damage_fmt[] = "%s TAKES %d DAMAGE.";     /* 1C5C */
static const char str_effect_is_state_fmt[] = "%s IS %s.";                   /* 1C70 */
static const char str_effect_self_destructs_fmt[] = "THE %s SELF-DESTRUCTS"; /* 1C7A */

// ------------------------------------------------------------------------------ helpers

// The original's 16-bit word of v, read as signed (otc_actions.c's act_s16, copied: CP_310 D-2's
// precedent).
static int16_t eff_s16(int32_t v)
{
    uint16_t u = (uint16_t)((uint32_t)v & 0xFFFFu);
    return u < 0x8000u ? (int16_t)u : (int16_t)((int32_t)u - 0x10000);
}

// A draw of rand x n / 8000h, the original's 16-bit quotient.
static int16_t eff_draw(int16_t n) { return eff_s16((int32_t)brand_rand(&g_rand) * n / 0x8000); }

// A roll of the dice {sides, count, bonus} on g_rand.
static int16_t eff_roll(uint8_t sides, uint8_t count, uint8_t bonus)
{
    DICE d = {sides, count, bonus};
    return dice_roll(&g_rand, &d);
}

// TA-1.0.1.10 AD-12 (c) (CP_306 D-7's rule): c's name when it holds a NUL in its 26 bytes, else
// proc_fatal(FATAL_PORT, 0, fn) before a copy or a format reads past the field.
static const char *eff_name(const CHARACTER *c, const char *fn)
{
    if (memchr(c->name, '\0', sizeof c->name) == NULL) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    return c->name;
}

// The original's strcpy of c's name into a 26-byte name buffer, under eff_name's guard.
static void eff_copy_name(char *buf, const CHARACTER *c, const char *fn)
{
    memcpy(buf, eff_name(c, fn), sizeof c->name);
}

// TA-1.0.1.10 AD-12 (c) (CP_317 C-5, D-3): a branch that reads through the target or its figure
// without its own test; the shipped game forms neither NULL there.
static void eff_need(const void *p, const char *fn)
{
    if (p == NULL) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
}

// The experience gain added to c's xp, the original's 32-bit add with carry, wrapping as its two
// words do (CP_317 D-1).
static void eff_xp(CHARACTER *c, int32_t gain)
{
    uint32_t sum = (uint32_t)c->xp + (uint32_t)gain;
    c->xp = sum <= (uint32_t)INT32_MAX ? (int32_t)sum
                                       : (int32_t)(sum - (uint32_t)INT32_MAX - 1u) - INT32_MAX - 1;
}

// mel_sound_play(sound, 6000, 6001) with the sound on.
static void eff_sound(uint8_t sound)
{
    if (g_prefs.sound != 0) {
        mel_sound_play(sound, SOUND_VOLUME, SOUND_PAN);
    }
}

// projectile_anim_play from a to b.
static void eff_proj(const FIGURE_POS *a, const FIGURE_POS *b, uint16_t kind)
{
    projectile_anim_play(a->x, a->y, b->x, b->y, kind);
}

// The cell (x, y) of the shown level's map, through the accessor (AD-12 (c); CP_317 C-5).
static OML_CELL *eff_cell(int16_t x, int16_t y, const char *fn)
{
    return deck_oml_cell(g_otc.map, (int32_t)x + (int32_t)y * g_otc.map->h.width, fn);
}

// The y-stepping loops' cell test (CP_317 C-5 (c); GD-1.0.1 RL-4): an index outside the cells is
// counted not visible and nothing is read, as no figure stands there; a row-wrapped index inside
// them is read as the original's.
static bool eff_stepped_visible(int16_t x, int16_t y)
{
    const OML_LEVEL *map = g_otc.map;
    int32_t index = (int32_t)x + (int32_t)y * map->h.width;
    if (index < 0 || index >= (int32_t)map->h.width * map->h.height) {
        return false;
    }
    return (map->cells[index].flags & CELL_VISIBLE) != 0;
}

// The MSH image name, its error_exit when missing (behind C2's FATAL_FILE: CP_317 C-5 (a)).
static uint8_t *eff_image(const char *name, int16_t code)
{
    uint8_t *image = msh_load(name);
    if (image == NULL) {
        error_exit(code);
    }
    return image;
}

// spell_effect_apply's area damage: every figure with alive members on (x, y) takes damage through
// figure_spell_damage(fig, damage, 4, kind, flags, level), the caster gaining its experience.
static void eff_area_damage(CHARACTER *caster, int16_t x, int16_t y, int16_t damage, int16_t kind,
                            uint16_t flags, int16_t level)
{
    for (int16_t i = 0; i < g_otc.figure_count; i++) {
        FIGURE *f = &g_otc.figures[i];
        if (f->alive != 0 && f->pos.x == x && f->pos.y == y) {
            eff_xp(caster, figure_spell_damage(f, damage, 4, kind, flags, level));
        }
    }
}

// figure_condition_add(f, condition, rounds) on every figure with alive members on (x, y).
static void eff_area_condition(int16_t x, int16_t y, int16_t condition, int16_t rounds)
{
    for (int16_t i = 0; i < g_otc.figure_count; i++) {
        FIGURE *f = &g_otc.figures[i];
        if (f->alive != 0 && f->pos.x == x && f->pos.y == y) {
            figure_condition_add(&g_otc, f, condition, rounds);
        }
    }
}

// The save draw of a mind spell: rand(20) below the save number.
static bool eff_saved_against(int16_t save) { return eff_draw(SAVE_DIE) < save; }

// CHARM PERSON's, SLEEP's and CHARM MONSTER's save number: an elf 19, a half-elf at most 14.
static int16_t eff_charm_save(const CHARACTER *t, int16_t save)
{
    if (t->race == RACE_ELF) {
        save = SAVE_ELF;
    }
    if (t->race == RACE_HALF_ELF && save > SAVE_HALF_ELF_CAP - 1) {
        save = SAVE_HALF_ELF_CAP;
    }
    return save;
}

// ------------------------------------------------------------------------------ OVL09

// The first half of the effects, item->effects[slot].effect against 46 numbers and 42h-49h, each
// test independent (CP_317 D-3; otc-spells.md "The effects" and "The spells"): the "NOT
// IMPLEMENTED" boxes; the areas around the target cursor (the 3 x 3 and 5 x 5 visible cells
// through deck_oml_cell, figure_spell_damage's experience added in 32 bits); the map effects with
// g_otc.level; the bolts; the mind spells' saves; the conditions on the caster, the target or a
// member figure_target_member picks, each picked copy written at its index and freed. With a name
// set, "%s IS %s." (0Fh) with it and "UNEFFECTED" or the new state. GD-1.0.1 PD-17: SLEEP with no
// target ends after its projectile. GD-1.0.1 PD-29: MIRROR IMAGE's 3Bh for L / 3 + 3, no draw.
// GD-1.0.1 PD-63 at ARMOUR: the DEX index at most 18 (AD-20). A branch reading through target or
// target_fig without its own test is proc_fatal(FATAL_PORT, 0, "spell_effect_apply") on NULL, as is
// a name with no NUL before its copy or format (AD-12 (c)); the name buffer starts empty (the
// original's is unset, read only where a member cannot be missing). Returns target. side is unused,
// as the original's. Original: OTC spell_effect_apply (OVL09:0000)
CHARACTER *spell_effect_apply(CHARACTER *caster, CHARACTER *target, FIGURE *target_fig, ITEM *item,
                              FIGURE_POS *caster_pos, FIGURE_POS *target_pos, int16_t side,
                              int16_t slot)
{
    SJ_TRACE_FN();
    const char *fn = "spell_effect_apply";
    (void)side;
    char name[26] = "";
    const char *state = str_spell_state_uneffected;
    bool named = false;
    int16_t member = 0;
    int16_t damage = 0;
    CHARACTER *m = NULL;
    uint8_t effect = item->effects[slot].effect;
    uint8_t level = caster->level;
    FIGURE_POS *cp = caster_pos;
    FIGURE_POS *tp = target_pos;

    if (effect == EF_READ_MAGIC) {
        gui_message_box(str_spell_read_magic_ni, COLOR_MESSAGE, 0, 0);
    }
    if (effect == EF_IDENTIFY) {
        gui_message_box(str_spell_identify_ni, COLOR_MESSAGE, 0, 0);
    }
    if (effect >= EF_SUMMON_FIRST && effect <= EF_SUMMON_LAST) {
        gui_message_box(str_spell_summon_ni, COLOR_MESSAGE, 0, 0);
    }
    if (effect == EF_FIREBALL) {
        uint8_t *image = eff_image(str_msh_fireball, ERROR_FIREBALL);
        eff_proj(cp, tp, PROJ_FIREBALL);
        eff_sound(SOUND_1BH);
        explosion_anim_play(tp->x, tp->y, image, 2, 1);
        mem_free(image, str_msh_fireball);
        if (item->damage_sm.count == 0) {
            damage = eff_roll(6, level > 10 ? 10 : level, 0);
        } else {
            damage = dice_roll(&g_rand, &item->damage_sm);
        }
        int16_t y = (int16_t)(g_otc.target_y - 1);
        for (int16_t row = 0; row < 3; row++, y++) {
            for (int16_t x = (int16_t)(g_otc.target_x - 1), col = 0; col < 3; col++, x++) {
                if ((eff_cell(x, y, fn)->flags & CELL_VISIBLE) != 0) {
                    eff_area_damage(caster, x, y, damage, 0, 0, 3);
                }
            }
        }
    }
    if (effect == EF_SILENCE) {
        uint8_t *image = eff_image(str_msh_praystrm, ERROR_SILENCE);
        eff_proj(cp, tp, PROJ_7);
        eff_sound(SOUND_19H);
        explosion_anim_play(tp->x, tp->y, image, 2, 1);
        mem_free(image, str_msh_praystrm);
        memcpy(name, str_spell_the_area, sizeof str_spell_the_area);
        named = true;
        state = str_spell_state_silent;
        int16_t y = (int16_t)(g_otc.target_y - 1);
        for (int16_t row = 0; row < 3; row++, y++) {
            for (int16_t x = (int16_t)(g_otc.target_x - 1), col = 0; col < 3; col++, x++) {
                combat_effect_add(&g_otc, x, y, MAP_SILENCE, (uint8_t)(level << 1));
            }
        }
    }
    if (effect == EF_STINKING_CLOUD) {
        eff_sound(SOUND_18H);
        eff_proj(cp, tp, PROJ_7);
        int16_t y = (int16_t)(g_otc.target_y - 1);
        for (int16_t row = 0; row < 3; row++, y++) {
            for (int16_t x = (int16_t)(g_otc.target_x - 1), col = 0; col < 3; col++, x++) {
                combat_effect_add(&g_otc, x, y, MAP_CLOUD, level);
            }
        }
    }
    if (effect == EF_GUST) {
        uint8_t *image = eff_image(str_msh_praystrm, ERROR_GUST);
        eff_proj(cp, tp, PROJ_6);
        eff_sound(SOUND_17H);
        explosion_anim_play(tp->x, tp->y, image, 2, 1);
        mem_free(image, str_msh_praystrm);
        int16_t y = (int16_t)(g_otc.target_y - 1);
        for (int16_t row = 0; row < 3; row++, y++) {
            for (int16_t x = (int16_t)(g_otc.target_x - 1), col = 0; col < 3; col++, x++) {
                combat_effect_remove(&g_otc, x, y, g_otc.level, MAP_CLOUD);
                combat_effect_remove(&g_otc, x, y, g_otc.level, MAP_GAS);
            }
        }
    }
    if (effect == EF_CLOUD_KILL) {
        eff_sound(SOUND_18H);
        eff_proj(cp, tp, PROJ_7);
        int16_t y = (int16_t)(g_otc.target_y - 1);
        for (int16_t row = 0; row < 3; row++, y++) {
            for (int16_t x = (int16_t)(g_otc.target_x - 1), col = 0; col < 3; col++, x++) {
                combat_effect_add(&g_otc, x, y, MAP_GAS, level);
            }
        }
    }
    if (effect == EF_DISPEL_MAGIC) {
        uint8_t *image = eff_image(str_msh_praystrm, ERROR_DISPEL);
        eff_proj(cp, tp, PROJ_6);
        eff_sound(SOUND_17H);
        explosion_anim_play(tp->x, tp->y, image, 2, 1);
        mem_free(image, str_msh_praystrm);
        int16_t y = (int16_t)(g_otc.target_y - 1);
        for (int16_t row = 0; row < 3; row++, y++) {
            for (int16_t x = (int16_t)(g_otc.target_x - 1), col = 0; col < 3; col++, x++) {
                if (eff_draw(DISPEL_DIE) < DISPEL_CHANCE) {
                    combat_effect_remove(&g_otc, x, y, g_otc.level, MAP_SILENCE);
                    combat_effect_remove(&g_otc, x, y, g_otc.level, MAP_CLOUD);
                    combat_effect_remove(&g_otc, x, y, g_otc.level, MAP_GAS);
                }
                if ((eff_cell(x, y, fn)->flags & CELL_VISIBLE) == 0) {
                    continue;
                }
                for (int16_t i = 0; i < g_otc.figure_count; i++) {
                    FIGURE *f = &g_otc.figures[i];
                    if (f->alive != 0 && f->pos.x == x && f->pos.y == y &&
                        eff_draw(DISPEL_DIE) < DISPEL_CHANCE) {
                        CHARACTER *held = figure_member_read(&g_otc, f, 0);
                        char_condition_clear(held, COND_HELD);
                        figure_member_write(&g_otc, held, f, 0);
                        mem_free(held, NULL);
                    }
                }
            }
        }
    }
    if (effect == EF_ICE_STORM) {
        uint8_t *image = eff_image(str_msh_icestrm, ERROR_ICE_STORM);
        eff_proj(cp, tp, PROJ_ICE);
        eff_sound(SOUND_1BH);
        explosion_anim_play(tp->x, tp->y, image, 3, 1);
        mem_free(image, str_msh_icestrm);
        damage = item->damage_sm.count == 0 ? 10 : dice_roll(&g_rand, &item->damage_sm);
        int16_t y = (int16_t)(g_otc.target_y - 2);
        for (int16_t row = 0; row < 5; row++, y++) {
            for (int16_t x = (int16_t)(g_otc.target_x - 2), col = 0; col < 5; col++, x++) {
                if ((eff_cell(x, y, fn)->flags & CELL_VISIBLE) != 0) {
                    eff_area_damage(caster, x, y, damage, 5, 2, 4);
                }
            }
        }
    }
    if (effect == EF_LIGHTNING) {
        if (item->damage_sm.count == 0) {
            damage = eff_roll(6, level > 10 ? 10 : level, 0);
        } else {
            damage = dice_roll(&g_rand, &item->damage_sm);
        }
        eff_sound(SOUND_1AH);
        eff_xp(caster, lightning_bolt(cp->x, cp->y, tp->x, tp->y, damage));
    }
    if (effect == EF_CONE_OF_COLD) {
        damage = item->damage_sm.count == 0 ? eff_roll(4, 1, level)
                                            : dice_roll(&g_rand, &item->damage_sm);
        eff_sound(SOUND_1BH);
        eff_xp(caster, cone_of_cold(cp->x, cp->y, tp->x, tp->y, damage, (int16_t)(level / 2 + 1)));
    }
    if (effect == EF_CHARM_PERSON) {
        eff_need(target, fn);
        eff_need(target_fig, fn);
        eff_proj(cp, tp, PROJ_6);
        eff_copy_name(name, target, fn);
        named = true;
        int16_t save = eff_charm_save(target, char_save_number(target, 4, 6, 1));
        if (eff_saved_against(save) && (target->creature_bits & CREATURE_UNDEAD) == 0 &&
            (target->immunity & IMMUNE_MIND) == 0 && target->small == 0 &&
            target->race < RACE_MONSTER) {
            figure_condition_add(&g_otc, target_fig, COND_CHARMED, 0);
            state = str_spell_state_charmed;
        }
    }
    if (effect == EF_SLEEP) {
        eff_proj(cp, tp, PROJ_9);
        if (target != NULL) { // GD-1.0.1 PD-17
            eff_need(target_fig, fn);
            eff_copy_name(name, target, fn);
            named = true;
            int16_t save = eff_charm_save(target, char_save_number(target, 4, 6, 1));
            if (eff_saved_against(save) && (target->creature_bits & CREATURE_UNDEAD) == 0 &&
                target->small == 0) {
                figure_condition_add(&g_otc, target_fig, COND_ASLEEP, 0);
                state = str_spell_state_asleep;
            }
        }
    }
    if (effect == EF_COLOR_SPRAY) {
        eff_need(target, fn);
        eff_need(target_fig, fn);
        eff_sound(SOUND_19H);
        eff_proj(cp, tp, PROJ_9);
        int16_t save = char_save_number(target, 4, 7, 1);
        if (eff_saved_against(save) && (target->creature_bits & CREATURE_UNDEAD) == 0) {
            if (eff_s16((int32_t)target->level - (int32_t)level) < 4) {
                damage = eff_roll(4, 1, 0);
                figure_condition_add(&g_otc, target_fig, COND_STUNNED, damage);
            } else {
                figure_condition_add(&g_otc, target_fig, COND_STUNNED, 1);
            }
        }
    }
    if (effect == EF_STICKS_TO_SNAKES) {
        eff_need(target_fig, fn);
        eff_sound(SOUND_1AH);
        eff_proj(cp, tp, PROJ_9);
        m = figure_target_member(&g_otc, target_fig, &member, &g_rand);
        if (m != NULL) {
            char_condition_add(m, COND_SNAKES, (uint8_t)(level << 1));
            figure_member_write(&g_otc, m, target_fig, member);
            mem_free(m, NULL);
        }
    }
    if (effect == EF_DIMENSION_DOOR) {
        eff_sound(SOUND_17H);
        eff_proj(cp, cp, PROJ_9);
        cp->x = tp->x;
        cp->y = tp->y;
        combat_view_follow(caster_pos);
        eff_sound(SOUND_17H);
        eff_proj(tp, tp, PROJ_9);
    }
    if (effect == EF_ENLARGE) {
        eff_need(target, fn);
        eff_need(target_fig, fn);
        eff_sound(SOUND_17H);
        eff_proj(cp, tp, PROJ_7);
        eff_copy_name(name, target, fn);
        named = true;
        if (eff_saved_against(char_save_number(target, 4, 6, 1))) {
            if (char_has_condition(target, COND_REDUCED) == 0) {
                figure_condition_add(&g_otc, target_fig, COND_ENLARGED, 0);
                state = str_spell_state_enlarged;
            } else {
                figure_condition_remove(&g_otc, target_fig, COND_REDUCED);
                state = str_spell_state_un_reduced;
            }
        }
    }
    if (effect == EF_REDUCE) {
        eff_need(target, fn);
        eff_need(target_fig, fn);
        eff_sound(SOUND_17H);
        eff_proj(cp, tp, PROJ_7);
        eff_copy_name(name, target, fn);
        named = true;
        if (eff_saved_against(char_save_number(target, 4, 6, 1))) {
            if (char_has_condition(target, COND_STONESKIN) == 0) { // 35h, kept (GD §13)
                figure_condition_add(&g_otc, target_fig, COND_REDUCED, 0);
                state = str_spell_state_un_reduced + 3;
            } else {
                figure_condition_remove(&g_otc, target_fig, COND_ENLARGED);
                state = str_spell_state_un_enlarged;
            }
        }
    }
    if (effect == EF_FRIENDS) {
        eff_need(target, fn);
        eff_sound(SOUND_19H);
        eff_proj(cp, tp, PROJ_8);
        eff_copy_name(name, target, fn);
        named = true;
        if (char_has_condition(caster, COND_FRIENDS) == 0) {
            state = str_spell_state_friendly;
            damage = eff_roll(4, 2, 0);
            char_condition_add(caster, COND_FRIENDS, (uint8_t)(caster->level + eff_draw(4) + 1));
            caster->abilities[AB_CHA] = (uint8_t)(caster->abilities[AB_CHA] + (uint8_t)damage);
        }
    }
    if (effect == EF_SPARK) {
        eff_need(target_fig, fn);
        eff_sound(SOUND_18H);
        eff_proj(cp, tp, PROJ_SPARK);
        if (item->damage_sm.count == 0) {
            int16_t bonus = (int16_t)(uint8_t)(level << 1);
            damage = eff_roll(3, 1, (uint8_t)(bonus > 0x14 ? 0x14 : bonus));
        } else {
            damage = dice_roll(&g_rand, &item->damage_sm);
        }
        eff_xp(caster, figure_spell_damage(target_fig, damage, 4, 0, 0, 1));
    }
    if (effect == EF_MAGIC_MISSILE) {
        eff_need(target, fn);
        eff_need(target_fig, fn);
        eff_sound(SOUND_1AH);
        eff_proj(cp, tp, PROJ_MISSILE);
        if (item->damage_sm.count == 0) {
            int16_t missiles = (int16_t)(level / 2 + 1);
            if (missiles > 5) {
                missiles = 5;
            }
            damage = 0;
            for (int16_t i = 0; i < missiles; i++) {
                damage = eff_s16((int32_t)damage + eff_roll(4, 1, 0));
            }
        } else {
            damage = dice_roll(&g_rand, &item->damage_sm);
        }
        if (char_has_condition(target, COND_SHIELD) == 0) {
            eff_xp(caster, figure_spell_damage(target_fig, damage, 4, 0, 3, 1));
        } else {
            snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_spell_magic_shield_fmt,
                     eff_name(target, fn));
            combat_message(g_sprintf_buf, COLOR_MESSAGE);
        }
    }
    if (effect == EF_PROT_EVIL) {
        eff_need(target, fn);
        eff_need(target_fig, fn);
        eff_proj(cp, tp, PROJ_9);
        char_condition_add(target, COND_PROT_EVIL, (uint8_t)(level << 1));
        figure_member_write(&g_otc, target, target_fig, 0);
    }
    if (effect == EF_FIRE_SHIELD_HEAT) {
        eff_proj(cp, tp, PROJ_8);
        char_condition_add(caster, COND_FIRE_SHIELD_HEAT, (uint8_t)(level + 2));
        deck_order_figure(&g_otc, fn)->flags |= FIG_FIRE_SHIELD;
    }
    if (effect == EF_FIRE_SHIELD_COLD) {
        eff_proj(cp, tp, PROJ_8);
        char_condition_add(caster, COND_FIRE_SHIELD_COLD, (uint8_t)(level + 2));
        deck_order_figure(&g_otc, fn)->flags |= FIG_FIRE_SHIELD;
    }
    if (effect == EF_PROT_GOOD) {
        eff_need(target, fn);
        eff_need(target_fig, fn);
        eff_proj(cp, tp, PROJ_9);
        char_condition_add(target, COND_PROT_GOOD, (uint8_t)(level << 1));
        figure_member_write(&g_otc, target, target_fig, 0);
    }
    if (effect == EF_SHIELD) {
        eff_proj(cp, tp, PROJ_9);
        char_condition_add(caster, COND_SHIELD, (uint8_t)(level * 5));
    }
    if (effect == EF_MIRROR_IMAGE) {
        eff_proj(cp, tp, PROJ_9);
        eff_copy_name(name, caster, fn);
        named = true;
        state = str_spell_state_mirrored;
        char_condition_add(caster, COND_MIRROR_IMAGE, (uint8_t)(level / 3 + 3)); // GD-1.0.1 PD-29
    }
    if (effect == EF_KNOW_ALIGNMENT) {
        eff_need(target_fig, fn);
        eff_proj(cp, tp, PROJ_9);
        m = figure_target_member(&g_otc, target_fig, &member, &g_rand);
        if (m != NULL) {
            char alignment[30] = "";
            const char *text = char_alignment_name(m, alignment);
            snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_spell_the_s_is_s_fmt, eff_name(m, fn),
                     text);
            combat_message(g_sprintf_buf, COLOR_MESSAGE);
            mem_free(m, NULL);
        }
    }
    if (effect == EF_PROT_MISSILES) {
        eff_need(target, fn);
        eff_need(target_fig, fn);
        eff_proj(cp, tp, PROJ_8);
        char_condition_add(target, COND_PROT_MISSILES, (uint8_t)(level << 1));
        figure_member_write(&g_otc, target, target_fig, 0);
    }
    if (effect == EF_ARMOUR) {
        eff_need(target_fig, fn);
        eff_proj(cp, tp, PROJ_9);
        m = figure_target_member(&g_otc, target_fig, &member, &g_rand);
        if (m != NULL) {
            char_condition_add(m, COND_ARMOUR, (uint8_t)(level + 8));
            uint8_t dex = m->abilities[AB_DEX];
            if (dex > DEX_TABLE_TOP) { // GD-1.0.1 PD-63
                dex = DEX_TABLE_TOP;
            }
            m->ac_bonus = g_spell_dex_ac_adjust[dex];
            m->ac_bonus = (int8_t)(m->ac_bonus + ARMOUR_BASE);
            figure_member_write(&g_otc, m, target_fig, member);
            mem_free(m, NULL);
        }
    }
    if (effect == EF_CHILL_TOUCH) {
        eff_need(target, fn);
        eff_proj(cp, tp, PROJ_9);
        eff_copy_name(name, target, fn);
        named = true;
        state = str_spell_state_chilled;
        char_condition_add(caster, COND_CHILL_TOUCH, (uint8_t)(level + 3));
    }
    if (effect == EF_DETECT_MAGIC) {
        eff_proj(cp, tp, PROJ_9);
        char_condition_add(caster, COND_DETECT_MAGIC, (uint8_t)(level << 1));
    }
    if (effect == EF_DETECT_INVISIBILITY) {
        eff_proj(cp, tp, PROJ_9);
        char_condition_add(caster, COND_DETECT_INVISIBILITY, (uint8_t)(level * 5));
    }
    if (effect == EF_DETECT_UNDEAD) {
        eff_proj(cp, tp, PROJ_9);
        char_condition_add(caster, COND_DETECT_UNDEAD, 0x1E);
    }
    if (effect == EF_DETECT_EVIL) {
        eff_proj(cp, tp, PROJ_9);
        char_condition_add(caster, COND_DETECT_EVIL, (uint8_t)(level * 5));
    }
    if (effect == EF_DETECT_GOOD) {
        eff_proj(cp, tp, PROJ_9);
        char_condition_add(caster, COND_DETECT_GOOD, (uint8_t)(level * 5));
    }
    if (effect == EF_FIND_TRAPS) {
        eff_proj(cp, tp, PROJ_9);
        char_condition_add(caster, COND_FIND_TRAPS, 0x1E);
    }
    if (effect == EF_KNOCK) {
        uint8_t *image = eff_image(str_msh_praystrm, ERROR_KNOCK);
        eff_proj(cp, tp, PROJ_9);
        explosion_anim_play(tp->x, tp->y, image, 1, 1);
        mem_free(image, str_msh_praystrm);
        int16_t y = (int16_t)(g_otc.target_y - 1);
        for (int16_t row = 0; row < 3; row++, y++) {
            for (int16_t x = (int16_t)(g_otc.target_x - 1), col = 0; col < 3; col++, x++) {
                OML_CELL *cell = eff_cell(x, y, fn);
                if ((cell->flags & CELL_DOOR) != 0) {
                    cell->flags = (uint8_t)(cell->flags & ~CELL_LOCKED);
                }
            }
        }
    }
    if (effect == EF_INVISIBILITY) {
        eff_need(target, fn);
        eff_need(target_fig, fn);
        eff_proj(cp, tp, PROJ_9);
        char_condition_add(target, COND_INVISIBLE, 0);
        figure_member_write(&g_otc, target, target_fig, 0);
        target_fig->flags |= FIG_INVISIBLE;
    }
    if (effect == EF_RAY) {
        eff_need(target_fig, fn);
        eff_proj(cp, tp, PROJ_8);
        m = figure_target_member(&g_otc, target_fig, &member, &g_rand);
        named = true;
        if (m != NULL) {
            eff_copy_name(name, m, fn);
            state = str_spell_state_enfeebled;
            char_condition_add(m, COND_ENFEEBLED, level);
            m->abilities[AB_STR] = 5;
            figure_member_write(&g_otc, m, target_fig, member);
            mem_free(m, NULL);
        }
    }
    if (effect == EF_STRENGTH) {
        eff_need(target, fn);
        eff_need(target_fig, fn);
        eff_proj(cp, tp, PROJ_8);
        m = figure_target_member(&g_otc, target_fig, &member, &g_rand);
        eff_copy_name(name, target, fn);
        named = true;
        if (m != NULL) {
            state = str_spell_state_stronger;
            char_condition_add(m, COND_STRENGTH, (uint8_t)(level * 60));
            damage = eff_roll(6, 1, 0);
            if (m->abilities[AB_STR] == STR_MAX) {
                m->exc_str[0] = (uint8_t)(m->exc_str[0] + (uint8_t)(damage * 10));
            } else {
                m->abilities[AB_STR] = (uint8_t)(m->abilities[AB_STR] + (uint8_t)damage);
                // The cap and the excess compare and widen unsigned (OVL09:496C1 jbe, 496CC mov
                // ah,0), as the original's byte.
                if (m->abilities[AB_STR] > STR_MAX) {
                    damage = (int16_t)(m->abilities[AB_STR] - STR_MAX);
                    m->abilities[AB_STR] = STR_MAX;
                    m->exc_str[0] = (uint8_t)(m->exc_str[0] + (uint8_t)(damage * 10));
                }
            }
            figure_member_write(&g_otc, m, target_fig, member);
            mem_free(m, NULL);
        }
    }
    if (effect == EF_BLINDNESS) {
        eff_need(target, fn);
        eff_need(target_fig, fn);
        eff_proj(cp, tp, PROJ_6);
        eff_copy_name(name, target, fn);
        named = true;
        int16_t save = eff_s16((int32_t)char_save_number(target, 4, 7, 2) - level / 2);
        if (eff_saved_against(save)) {
            m = figure_target_member(&g_otc, target_fig, &member, &g_rand);
            if (m != NULL) {
                state = str_spell_state_blinded;
                char_condition_add(m, COND_BLINDED, 0);
                figure_member_write(&g_otc, m, target_fig, member);
                mem_free(m, NULL);
            }
        }
    }
    if (effect == EF_BLUR) {
        eff_proj(cp, tp, PROJ_7);
        char_condition_add(caster, COND_BLUR, (uint8_t)(level + 3));
    }
    if (effect == EF_MELF) {
        eff_need(target_fig, fn);
        eff_sound(SOUND_1AH);
        eff_proj(cp, tp, PROJ_MISSILE);
        if (item->damage_sm.count == 0) {
            int16_t arrows = (int16_t)(level / 3 + 1);
            damage = 0;
            for (int16_t i = 0; i < arrows; i++) {
                damage = eff_s16((int32_t)damage + eff_roll(4, 2, 0));
            }
        } else {
            damage = dice_roll(&g_rand, &item->damage_sm);
        }
        eff_xp(caster, figure_spell_damage(target_fig, damage, 4, 4, 3, 2));
    }
    if (effect == EF_SCARE) {
        eff_need(target, fn);
        eff_need(target_fig, fn);
        eff_proj(cp, tp, PROJ_6);
        eff_copy_name(name, target, fn);
        named = true;
        if ((target->creature_bits & CREATURE_UNDEAD) == 0 && level < 6) {
            int16_t save = eff_s16((int32_t)char_save_number(target, 4, 7, 2) - level / 2);
            if (target->race != RACE_HALF_ELF && target->race != RACE_ELF &&
                target->class_bits != CLASS_CLERIC) {
                save = -1;
            }
            if (eff_saved_against(save) && target->level < 6) {
                figure_condition_add(&g_otc, target_fig, COND_AFRAID, level);
                state = str_spell_state_afraid;
            }
        }
    }
    if (effect == EF_SPOOK) {
        eff_need(target, fn);
        eff_need(target_fig, fn);
        eff_proj(cp, tp, PROJ_6);
        eff_copy_name(name, target, fn);
        named = true;
        if ((target->creature_bits & CREATURE_UNDEAD) == 0) {
            int16_t save = eff_s16((int32_t)char_save_number(target, 4, 7, 1) + 3);
            if (eff_saved_against(save)) {
                figure_condition_add(&g_otc, target_fig, COND_AFRAID, level);
                state = str_spell_state_afraid;
            }
        }
    }
    if (named) {
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_spell_is_state_fmt, name, state);
        combat_message(g_sprintf_buf, COLOR_MESSAGE);
    }
    return target;
}

// ------------------------------------------------------------------------------ OVL18

// The y-stepping 3 x 3 of 10' PROTECTION FROM EVIL / GOOD and BLESS (GD §13, kept): the inner loop
// steps y, the outer x - 3 and y + 1, so the columns x - 1, x - 4 and x - 7 from rows y - 1, y + 3
// and y + 7 (otc-spells.md "Quirks (P5.67)"); each visible cell's figures get condition for rounds.
static void eff_stepped_area(int16_t condition, int16_t rounds)
{
    int16_t x = (int16_t)(g_otc.target_x - 1);
    int16_t y = (int16_t)(g_otc.target_y - 1);
    for (int16_t col = 0; col < 3; col++) {
        for (int16_t row = 0; row < 3; row++, y++) {
            if (eff_stepped_visible(x, y)) {
                eff_area_condition(x, y, condition, rounds);
            }
        }
        x = (int16_t)(x - 3);
        y++;
    }
}

// A member's death by SLAY LIVING or PHANTASMAL KILLER: the death sound, the user's 32-bit xp +
// the member's xp_value.
static void eff_slain(CHARACTER *user, CHARACTER *m)
{
    combat_death_sound(m);
    eff_xp(user, m->xp_value);
}

// The driver of every spell and used item (CP_317 D-4; otc-spells.md "The driver"): the bare touch
// item ("USE HAND", 1 attack); the target position target_fig's, or with no figure a stack
// FIGURE_POS zeroed but for x and y, the target cursor (AD-12 (d): no path reads its other
// fields); magic resistance (rand(100) below it: "THE %s IS UNAFFECTED." (0Fh) and nothing else).
// Each of the 5 slots with an effect, unless flags 8 and 80h: the charges - 1 (bit 0), - 2 (bit 1),
// - 3 (either); spell_effect_apply; this function's own effects in code order; "%s IS %s." (0Fh)
// once a branch has set the name (never reset between slots); flags |= 80h; the charges - 1 (bit
// 0), else - 2 (bit 1). After the slots, traits 20h with charges 0 or above 7Dh: id 0, "THE %s
// SELF-DESTRUCTS" (4). GD-1.0.1 PD-28: the hammer without dice deals 2, no draw. GD-1.0.1 PD-59:
// REMOVE CURSE's and STONESKIN's member-0 writes are merged against target's copy at entry (AD-9).
// The cures and causes without dice are proc_fatal(FATAL_PORT, 0, "item_effects_apply") (AD-12
// (d)), as are a branch reading through target or target_fig on NULL and a name with no NUL (AD-12
// (c)). Original: OTC item_effects_apply (OVL18:0000)
void item_effects_apply(CHARACTER *user, CHARACTER *target, FIGURE *target_fig, ITEM *item,
                        FIGURE_POS *user_pos, int16_t side)
{
    SJ_TRACE_FN();
    const char *fn = "item_effects_apply";
    char name[26] = "";
    const char *state = str_effect_state_uneffected;
    bool named = false;
    ITEM touch;
    memset(&touch, 0, sizeof touch);
    touch.attacks = 1;
    memcpy(touch.generic_name, str_effect_use_hand, sizeof str_effect_use_hand);
    FIGURE_POS cursor;
    memset(&cursor, 0, sizeof cursor);
    FIGURE_POS *tp = NULL;
    if (target_fig == NULL) {
        cursor.x = g_otc.target_x;
        cursor.y = g_otc.target_y;
        tp = &cursor;
    } else {
        tp = &target_fig->pos;
    }
    CHARACTER base; // GD-1.0.1 PD-59
    memset(&base, 0, sizeof base);
    if (target != NULL) {
        base = *target;
        if (target->magic_resistance != 0 && eff_draw(MR_DIE) < (int16_t)target->magic_resistance) {
            snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_effect_unaffected_fmt,
                     eff_name(target, fn));
            combat_message(g_sprintf_buf, COLOR_MESSAGE);
            return;
        }
    }
    int16_t amount = 0;
    int16_t member = 0;
    CHARACTER *m = NULL;
    FIGURE_POS *up = user_pos;
    for (int16_t slot = 0; slot < EFFECT_SLOTS; slot++) {
        ITEM_EFFECT *e = &item->effects[slot];
        if (e->effect == 0 || ((e->flags & SLOT_ONCE) != 0 && (e->flags & SLOT_APPLIED) != 0)) {
            continue;
        }
        if ((e->flags & SLOT_CHARGE_1) != 0) {
            item->charges = (uint8_t)(item->charges - 1);
        }
        if ((e->flags & SLOT_CHARGE_2) != 0) {
            item->charges = (uint8_t)(item->charges - 2);
        }
        if ((e->flags & SLOT_CHARGES) != 0) {
            item->charges = (uint8_t)(item->charges - 3);
        }
        spell_effect_apply(user, target, target_fig, item, user_pos, tp, side, slot);
        uint8_t effect = e->effect;
        uint8_t level = user->level;
        if (effect == EF_SPIRITUAL_HAMMER || effect == EF_HAMMER_STRIKE) {
            eff_need(target, fn);
            eff_need(target_fig, fn);
            eff_proj(up, tp, PROJ_HAMMER);
            if (item->damage_sm.count == 0) {
                amount = 2; // GD-1.0.1 PD-28
            } else {
                amount = dice_roll(&g_rand, &item->damage_sm);
            }
            touch.slayer_bonus = (uint8_t)(level / 6 + 1);
            if (attack_resolve(user, target, &touch, user_pos, tp, NULL, target_fig->side, 0) ==
                0) {
                combat_message(str_effect_hammer_misses, COLOR_MESSAGE);
            } else {
                eff_xp(user, figure_spell_damage(target_fig, amount, 4, 6, 3, 2));
            }
            touch.slayer_bonus = 0;
            if (effect == EF_SPIRITUAL_HAMMER) {
                char_condition_add(user, COND_HAMMER, (uint8_t)(user->level + 3));
            }
        }
        if (effect == EF_SLAY_LIVING) {
            eff_need(target, fn);
            eff_need(target_fig, fn);
            eff_sound(SOUND_18H);
            eff_proj(up, tp, PROJ_7);
            m = figure_target_member(&g_otc, target_fig, &member, &g_rand);
            if (m != NULL) {
                eff_copy_name(name, m, fn);
                named = true;
                if (eff_saved_against(char_save_number(target, 0, 7, 5))) {
                    eff_slain(user, m);
                    m->hp = HP_SLAIN;
                    figure_member_write(&g_otc, m, target_fig, member);
                    state = str_effect_state_slain;
                    target_fig->alive--;
                    target_fig->able--;
                }
                mem_free(m, NULL);
            }
        }
        if (effect == EF_DISPEL_EVIL) {
            eff_need(target_fig, fn);
            eff_proj(up, tp, PROJ_8);
            m = figure_target_member(&g_otc, target_fig, &member, &g_rand);
            if (m != NULL) {
                eff_copy_name(name, m, fn);
                named = true;
                if (attack_resolve(user, m, &touch, user_pos, tp, NULL, target_fig->side, 0) != 0 &&
                    (m->foe_bits & FOE_DISPELLABLE) != 0) {
                    combat_death_sound(m);
                    m->hp = HP_SLAIN;
                    figure_member_write(&g_otc, m, target_fig, member);
                    state = str_effect_state_disspelled;
                    target_fig->alive--;
                    target_fig->able--;
                }
                mem_free(m, NULL);
            }
        }
        if (effect == EF_SHOCKING_GRASP) {
            eff_need(target, fn);
            eff_need(target_fig, fn);
            eff_sound(SOUND_1AH);
            eff_proj(up, tp, PROJ_9);
            amount = item->damage_sm.count == 0 ? eff_roll(8, 1, level)
                                                : dice_roll(&g_rand, &item->damage_sm);
            if (attack_resolve(user, target, &touch, user_pos, tp, NULL, target_fig->side, 0) ==
                0) {
                char_condition_add(user, COND_GRASP, 0);
                combat_message(str_effect_spell_remains, COLOR_MESSAGE);
            } else {
                eff_xp(user, figure_spell_damage(target_fig, amount, 4, 1, 1, 1));
            }
        }
        if (effect == EF_BLINK) {
            eff_proj(up, tp, PROJ_7);
            char_condition_add(user, COND_BLINK, user->level);
        }
        if (effect == EF_HASTE) {
            eff_need(target, fn);
            eff_need(target_fig, fn);
            eff_proj(up, tp, PROJ_7);
            eff_copy_name(name, target, fn);
            named = true;
            if (char_has_condition(target, COND_SLOW) == 0) {
                figure_condition_add(&g_otc, target_fig, COND_HASTE, user->level);
                state = str_effect_state_hasted;
            } else {
                figure_condition_remove(&g_otc, target_fig, COND_SLOW);
                state = str_effect_state_un_slowed;
            }
        }
        if (effect == EF_SLOW) {
            eff_need(target, fn);
            eff_need(target_fig, fn);
            eff_proj(up, tp, PROJ_7);
            eff_copy_name(name, target, fn);
            named = true;
            if (char_has_condition(target, COND_HASTE) == 0) {
                figure_condition_add(&g_otc, target_fig, COND_SLOW, (int16_t)(user->level + 3));
                state = str_effect_state_un_slowed + 3;
            } else {
                figure_condition_remove(&g_otc, target_fig, COND_HASTE);
                state = str_effect_state_un_hasted;
            }
        }
        if (effect == EF_INVISIBILITY_10) {
            uint8_t *image = eff_image(str_effect_msh_praystrm, ERROR_INVISIBILITY_10);
            eff_proj(up, tp, PROJ_6);
            explosion_anim_play(tp->x, tp->y, image, 1, 1);
            mem_free(image, str_effect_msh_praystrm);
            int16_t y = (int16_t)(g_otc.target_y - 1);
            for (int16_t row = 0; row < 3; row++, y++) {
                for (int16_t x = (int16_t)(g_otc.target_x - 1), col = 0; col < 3; col++, x++) {
                    if ((eff_cell(x, y, fn)->flags & CELL_VISIBLE) == 0) {
                        continue;
                    }
                    for (int16_t i = 0; i < g_otc.figure_count; i++) {
                        FIGURE *f = &g_otc.figures[i];
                        if (f->alive != 0 && f->pos.x == x && f->pos.y == y) {
                            figure_condition_add(&g_otc, f, COND_INVISIBLE, 0);
                            f->flags |= FIG_INVISIBLE;
                        }
                    }
                }
            }
        }
        if (effect == EF_PROT_EVIL_10) {
            eff_proj(up, tp, PROJ_6);
            eff_stepped_area(COND_PROT_EVIL, (int16_t)(user->level << 1));
        }
        if (effect == EF_PROT_GOOD_10) {
            eff_proj(up, tp, PROJ_6);
            eff_stepped_area(COND_PROT_GOOD, (int16_t)(user->level << 1));
        }
        if (effect == EF_HOLD_UNDEAD) {
            eff_need(target, fn);
            eff_need(target_fig, fn);
            eff_proj(up, tp, PROJ_7);
            eff_copy_name(name, target, fn);
            named = true;
            if ((target->creature_bits & CREATURE_400H) != 0 &&
                (target->immunity & IMMUNE_MIND) == 0 &&
                eff_saved_against(char_save_number(target, 4, 7, 3))) {
                figure_condition_add(&g_otc, target_fig, COND_HELD, (int16_t)(user->level + 3));
                state = str_effect_state_held;
            }
        }
        if (effect == EF_VAMPIRIC_TOUCH) {
            eff_proj(up, tp, PROJ_6);
            char_condition_add(user, COND_VAMPIRIC_TOUCH, 0);
        }
        if (effect == EF_CHARM_MONSTER) {
            eff_need(target, fn);
            eff_need(target_fig, fn);
            eff_proj(up, tp, PROJ_6);
            eff_copy_name(name, target, fn);
            named = true;
            int16_t save = eff_charm_save(target, char_save_number(target, 4, 7, 4));
            if (eff_saved_against(save) && (target->creature_bits & CREATURE_400H) == 0 &&
                (target->immunity & IMMUNE_MIND) == 0) {
                figure_condition_add(&g_otc, target_fig, COND_CHARMED, 0);
                state = str_effect_state_charmed;
            }
        }
        if (effect == EF_CONFUSION) {
            eff_need(target, fn);
            eff_need(target_fig, fn);
            eff_proj(up, tp, PROJ_6);
            eff_copy_name(name, target, fn);
            named = true;
            int16_t save = eff_s16((int32_t)char_save_number(target, 4, 7, 4) + 2);
            if (eff_saved_against(save) && (target->creature_bits & CREATURE_400H) == 0) {
                figure_condition_add(&g_otc, target_fig, COND_CONFUSED, (int16_t)(user->level + 2));
                state = str_effect_state_confused;
            }
        }
        if (effect == EF_FEAR) {
            eff_need(target, fn);
            eff_need(target_fig, fn);
            eff_proj(up, tp, PROJ_6);
            eff_copy_name(name, target, fn);
            named = true;
            if ((target->creature_bits & CREATURE_400H) == 0 &&
                eff_saved_against(char_save_number(target, 4, 7, 4)) && target->level < 6) {
                figure_condition_add(&g_otc, target_fig, COND_AFRAID, user->level);
                state = str_effect_state_afraid;
            }
        }
        if (effect == EF_FUMBLE) {
            eff_need(target, fn);
            eff_need(target_fig, fn);
            eff_proj(up, tp, PROJ_8);
            eff_copy_name(name, target, fn);
            named = true;
            if (eff_saved_against(char_save_number(target, 4, 7, 4)) &&
                (target->creature_bits & CREATURE_400H) == 0) {
                figure_condition_add(&g_otc, target_fig, COND_CONFUSED, (int16_t)(user->level + 2));
                state = str_effect_state_clumsy;
            }
        }
        if (effect == EF_MINOR_GLOBE) {
            eff_proj(up, tp, PROJ_7);
            char_condition_add(user, COND_MINOR_GLOBE, user->level);
        }
        if (effect == EF_REMOVE_CURSE) {
            eff_need(target, fn);
            eff_need(target_fig, fn);
            eff_proj(up, tp, PROJ_7);
            figure_condition_remove(&g_otc, target_fig, COND_CURSE);
            figure_condition_remove(&g_otc, target_fig, COND_BESTOW_CURSE);
            figure_condition_remove(&g_otc, target_fig, COND_CURSE_10H);
            deck_member_write_merged(&g_otc, target, &base, target_fig, 0); // GD-1.0.1 PD-59
        }
        if (effect == EF_BESTOW_CURSE) {
            eff_need(target, fn);
            eff_need(target_fig, fn);
            eff_proj(up, tp, PROJ_7);
            figure_condition_add(&g_otc, target_fig, COND_BESTOW_CURSE,
                                 eff_s16((int32_t)user->level * 10));
            eff_copy_name(name, target, fn);
            named = true;
            state = str_effect_state_cursed;
        }
        if (effect == EF_PHANTASMAL_KILLER) {
            eff_need(target, fn);
            eff_need(target_fig, fn);
            eff_proj(up, tp, PROJ_6);
            eff_copy_name(name, target, fn);
            named = true;
            int16_t save = eff_s16((int32_t)char_save_number(target, 0, 7, 4) - user->level / 4);
            if (eff_saved_against(save)) {
                m = figure_target_member(&g_otc, target_fig, &member, &g_rand);
                if (m != NULL) {
                    eff_slain(user, m);
                    m->hp = HP_SLAIN;
                    target_fig->alive--;
                    target_fig->able--;
                    figure_member_write(&g_otc, m, target_fig, member);
                    mem_free(m, NULL);
                    state = str_effect_state_slain;
                }
            }
        }
        if (effect == EF_STONESKIN) {
            eff_need(target, fn);
            eff_need(target_fig, fn);
            eff_proj(up, tp, PROJ_6);
            amount = eff_s16((int32_t)eff_roll(4, 1, 0) + user->level / 2 + 1);
            char_condition_add(target, COND_STONESKIN, (uint8_t)amount);
            deck_member_write_merged(&g_otc, target, &base, target_fig, 0); // GD-1.0.1 PD-59
        }
        if (effect == EF_FEEBLE_MIND) {
            eff_need(target, fn);
            eff_need(target_fig, fn);
            eff_proj(up, tp, PROJ_8);
            eff_copy_name(name, target, fn);
            named = true;
            m = figure_target_member(&g_otc, target_fig, &member, &g_rand);
            if (m != NULL && (m->class_bits == CLASS_CLERIC || m->class_bits == CLASS_MAGE)) {
                int16_t save = char_save_number(m, 4, 7, 5);
                save = eff_s16((int32_t)save + (m->class_bits == CLASS_CLERIC ? -1 : 2));
                if (eff_saved_against(save)) {
                    char_condition_add(m, COND_FEEBLE_MIND, 0);
                    m->abilities[AB_INT] = 3;
                    figure_member_write(&g_otc, m, target_fig, member);
                    state = str_effect_state_enfeebled;
                }
            }
            if (m != NULL) {
                mem_free(m, NULL);
            }
        }
        if (effect == EF_HOLD_MONSTER) {
            eff_need(target, fn);
            eff_need(target_fig, fn);
            eff_proj(up, tp, PROJ_8);
            eff_copy_name(name, target, fn);
            named = true;
            if ((target->creature_bits & CREATURE_400H) == 0 &&
                (target->immunity & IMMUNE_MIND) == 0 &&
                eff_saved_against(char_save_number(target, 4, 7, 5))) {
                figure_condition_add(&g_otc, target_fig, COND_HELD, (int16_t)(user->level + 3));
                state = str_effect_state_held;
            }
        }
        if (effect == EF_CHAOS) {
            eff_need(target, fn);
            eff_need(target_fig, fn);
            eff_proj(up, tp, PROJ_6);
            eff_copy_name(name, target, fn);
            named = true;
            int16_t save = eff_s16((int32_t)char_save_number(target, 4, 7, 5) + 2);
            if (target->level < user->level) {
                save = 0;
            }
            if (eff_saved_against(save) && (target->creature_bits & CREATURE_400H) == 0) {
                figure_condition_add(&g_otc, target_fig, COND_CONFUSED, (int16_t)(user->level + 2));
                state = str_effect_state_confused;
            }
        }
        if (effect == EF_BLESS) {
            eff_proj(up, tp, PROJ_7);
            eff_stepped_area(COND_BLESS, 6);
        }
        if (effect == EF_CURSE) {
            eff_need(target, fn);
            eff_need(target_fig, fn);
            eff_proj(up, tp, PROJ_7);
            eff_copy_name(name, target, fn);
            named = true;
            figure_condition_add(&g_otc, target_fig, COND_CURSE,
                                 eff_s16((int32_t)user->level * 10));
            state = str_effect_state_cursed;
        }
        if (effect == EF_CURE_LIGHT || effect == EF_CURE_SERIOUS || effect == EF_CURE_CRITICAL ||
            effect == EF_LIGHT_POTION) {
            eff_need(target_fig, fn);
            eff_proj(up, tp, PROJ_9);
            if (item->damage_sm.count == 0) { // AD-12 (d): the original heals a stale word
                proc_fatal(FATAL_PORT, 0, fn);
            }
            amount = dice_roll(&g_rand, &item->damage_sm);
            figure_hp_adjust(target_fig, amount, 0);
        }
        if (effect == EF_CAUSE_LIGHT || effect == EF_CAUSE_SERIOUS || effect == EF_CAUSE_CRITICAL) {
            eff_need(target, fn);
            eff_need(target_fig, fn);
            eff_proj(up, tp, PROJ_9);
            if (item->damage_sm.count == 0) { // AD-12 (d): the original's stale word
                proc_fatal(FATAL_PORT, 0, fn);
            }
            amount = dice_roll(&g_rand, &item->damage_sm);
            if (attack_resolve(user, target, &touch, user_pos, tp, NULL, target_fig->side, 0) !=
                0) {
                figure_hp_adjust(target_fig, eff_s16(-(int32_t)amount), 0);
            }
        }
        if (effect == EF_HOLD_PERSON) {
            eff_need(target, fn);
            eff_need(target_fig, fn);
            eff_proj(up, tp, PROJ_8);
            eff_copy_name(name, target, fn);
            named = true;
            if ((target->creature_bits & CREATURE_400H) == 0 &&
                (target->immunity & IMMUNE_MIND) == 0 &&
                eff_saved_against(char_save_number(target, 4, 7, 2)) && target->small == 0 &&
                target->race < RACE_MONSTER) {
                figure_condition_add(&g_otc, target_fig, COND_HELD, (int16_t)(user->level + 3));
                state = str_effect_state_held;
            }
        }
        if (effect == EF_RESIST_FIRE || effect == EF_RESIST_COLD) {
            eff_need(target_fig, fn);
            eff_proj(up, tp, PROJ_9);
            m = figure_target_member(&g_otc, target_fig, &member, &g_rand);
            if (m != NULL) {
                char_condition_add(
                    m, effect == EF_RESIST_FIRE ? COND_RESIST_FIRE : COND_RESIST_COLD, user->level);
                figure_member_write(&g_otc, m, target_fig, member);
                mem_free(m, NULL);
            }
        }
        if (effect == EF_SLOW_POISON) {
            eff_need(target, fn);
            eff_need(target_fig, fn);
            eff_proj(up, tp, PROJ_9);
            m = figure_target_member(&g_otc, target_fig, &member, &g_rand);
            if (m != NULL) {
                eff_copy_name(name, target, fn);
                named = true;
                state = str_effect_state_less_ill;
                char_condition_add(m, COND_SLOW_POISON, (uint8_t)(user->level * 60));
                figure_member_write(&g_otc, m, target_fig, member);
                mem_free(m, NULL);
            }
        }
        if (effect == EF_SNAKE_CHARM) {
            eff_need(target, fn);
            eff_need(target_fig, fn);
            eff_proj(up, tp, PROJ_9);
            if ((target->foe_bits & FOE_SNAKE_CHARMABLE) != 0 &&
                eff_saved_against(char_save_number(target, 4, 7, 2))) {
                amount = eff_s16((int32_t)eff_roll(4, 1, 4) * 10);
                figure_condition_add(&g_otc, target_fig, COND_HELD, amount);
            }
        }
        if (effect == EF_CURE_BLINDNESS || effect == EF_CURE_DISEASE ||
            effect == EF_REMOVE_PARALYSIS || effect == EF_NEUTRALIZE_POISON) {
            eff_need(target, fn);
            eff_need(target_fig, fn);
            eff_proj(up, tp, PROJ_9);
            m = figure_target_member(&g_otc, target_fig, &member, &g_rand);
            if (m != NULL) {
                eff_copy_name(name, target, fn);
                named = true;
                state = str_effect_state_cured;
                int16_t cured = COND_BLINDED;
                if (effect == EF_CURE_DISEASE) {
                    state = str_effect_state_feels_less_ill;
                    cured = COND_DISEASED;
                } else if (effect == EF_REMOVE_PARALYSIS) {
                    cured = COND_PARALYSED;
                } else if (effect == EF_NEUTRALIZE_POISON) {
                    cured = COND_POISONED;
                }
                char_condition_clear(m, cured);
                figure_member_write(&g_otc, m, target_fig, member);
                mem_free(m, NULL);
            }
        }
        if (effect == EF_BLINDNESS || effect == EF_CAUSE_DISEASE) {
            eff_need(target, fn);
            eff_need(target_fig, fn);
            eff_proj(up, tp, PROJ_9);
            m = figure_target_member(&g_otc, target_fig, &member, &g_rand);
            if (m != NULL) {
                eff_copy_name(name, target, fn);
                named = true;
                if (attack_resolve(user, m, &touch, user_pos, tp, NULL, target_fig->side, 0) != 0) {
                    if (effect == EF_BLINDNESS) {
                        char_condition_add(m, COND_BLINDED, 0);
                    } else {
                        char_condition_add(m, COND_DISEASED, 1);
                    }
                    figure_member_write(&g_otc, m, target_fig, member);
                    state = effect == EF_BLINDNESS ? str_effect_state_blinded
                                                   : str_effect_state_diseased;
                }
                mem_free(m, NULL);
            }
        }
        if (effect == EF_PRAYER) {
            uint8_t *image = eff_image(str_effect_msh_praystrm, ERROR_PRAYER);
            eff_sound(SOUND_17H);
            explosion_anim_play(tp->x, tp->y, image, 4, 0);
            mem_free(image, str_effect_msh_praystrm);
            int16_t w = (int16_t)g_otc.map->h.width;
            int16_t y = (int16_t)(g_otc.view_cell / w);
            for (int16_t row = 0; row < PRAYER_ROWS; row++, y++) {
                for (int16_t x = (int16_t)(g_otc.view_cell % w), col = 0; col < PRAYER_COLS;
                     col++, x++) {
                    if ((eff_cell(x, y, fn)->flags & CELL_VISIBLE) == 0) {
                        continue;
                    }
                    for (int16_t i = 0; i < g_otc.figure_count; i++) {
                        FIGURE *f = &g_otc.figures[i];
                        if (f->alive != 0 && f->pos.x == x && f->pos.y == y) {
                            figure_condition_add(&g_otc, f,
                                                 (uint16_t)f->side == (uint16_t)side
                                                     ? COND_PRAYER_OWN
                                                     : COND_PRAYER_FOE,
                                                 user->level);
                        }
                    }
                }
            }
        }
        if (effect == EF_POISON) {
            eff_need(target, fn);
            eff_need(target_fig, fn);
            eff_proj(up, tp, PROJ_9);
            m = figure_target_member(&g_otc, target_fig, &member, &g_rand);
            if (m != NULL) {
                eff_copy_name(name, target, fn);
                named = true;
            }
            if (m == NULL ||
                attack_resolve(user, m, &touch, user_pos, tp, NULL, target_fig->side, 0) == 0) {
                state = str_effect_state_missed;
            } else {
                state = str_effect_state_poisoned;
                char_condition_add(m, COND_POISONED, 8);
                figure_member_write(&g_otc, m, target_fig, member);
            }
            if (m != NULL) {
                mem_free(m, NULL);
            }
        }
        if (effect == EF_FLAME_STRIKE) {
            eff_need(target_fig, fn);
            eff_sound(SOUND_1BH);
            eff_proj(up, tp, PROJ_FLAME);
            amount = dice_roll(&g_rand, &item->damage_sm);
            eff_xp(user, figure_spell_damage(target_fig, amount, 4, 0, 0, 5));
        }
        if (effect == EF_RAISE_DEAD) {
            eff_need(target_fig, fn);
            eff_proj(up, tp, PROJ_8);
            m = figure_target_member(&g_otc, target_fig, &member, &g_rand);
            if (m != NULL && m->hp < 1) {
                int16_t sign = m->hp < 0 ? -1 : 0;
                int16_t dead = eff_s16(((int32_t)m->hp ^ sign) - sign);
                if ((int16_t)user->level < dead || m->abilities3[AB_CON] < 2) {
                    m->hp = 0;
                    m->hp_copy = 0;
                    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_effect_turns_to_dust_fmt,
                             eff_name(m, fn));
                } else {
                    m->hp = 1;
                    m->abilities3[AB_CON] = (uint8_t)(m->abilities3[AB_CON] - 1);
                    m->abilities2[AB_CON] = m->abilities3[AB_CON];
                    m->abilities[AB_CON] = m->abilities3[AB_CON];
                    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_effect_raised_fmt,
                             eff_name(m, fn));
                }
                combat_message(g_sprintf_buf, COLOR_MESSAGE);
                figure_member_write(&g_otc, m, target_fig, member);
            }
            if (m != NULL) {
                mem_free(m, NULL);
            }
        }
        if (effect == EF_SLAY_LIVING) {
            eff_need(target, fn);
            eff_need(target_fig, fn);
            eff_sound(SOUND_18H);
            eff_proj(up, tp, PROJ_9);
            m = figure_target_member(&g_otc, target_fig, &member, &g_rand);
            if (m != NULL) {
                eff_copy_name(name, target, fn);
                named = true;
                if (eff_saved_against(char_save_number(m, 0, 7, 5))) {
                    eff_slain(user, m);
                    m->hp = HP_SLAIN;
                    m->hp_copy = 0;
                    target_fig->alive--;
                    target_fig->able--;
                    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_effect_is_slain_fmt,
                             eff_name(m, fn));
                    combat_message(g_sprintf_buf, COLOR_MESSAGE);
                    figure_member_write(&g_otc, m, target_fig, member);
                } else {
                    amount = eff_roll(6, 3, 0);
                    m->hp = eff_s16((int32_t)m->hp - amount);
                    if (m->hp < 1) {
                        eff_slain(user, m);
                        m->hp_copy = 0;
                        target_fig->alive--;
                        target_fig->able--;
                        if (m->hp > HP_SLAIN) {
                            target_fig->unconscious++;
                        }
                        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_effect_is_slain_fmt,
                                 eff_name(m, fn));
                    } else {
                        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_effect_takes_damage_fmt,
                                 eff_name(m, fn), amount);
                    }
                    combat_message(g_sprintf_buf, COLOR_MESSAGE);
                    figure_member_write(&g_otc, m, target_fig, member);
                }
                mem_free(m, NULL);
            }
        }
        if (named) {
            snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_effect_is_state_fmt, name, state);
            combat_message(g_sprintf_buf, COLOR_MESSAGE);
        }
        e->flags |= SLOT_APPLIED;
        if ((e->flags & SLOT_CHARGE_1) != 0) {
            item->charges = (uint8_t)(item->charges - 1);
        } else if ((e->flags & SLOT_CHARGE_2) != 0) {
            item->charges = (uint8_t)(item->charges - 2);
        }
    }
    if ((item->charges == 0 || item->charges > CHARGES_WRAPPED) &&
        (item->traits & TRAIT_SELF_DESTRUCT) != 0) {
        item->id = 0;
        if (memchr(item->name, '\0', sizeof item->name) == NULL) {
            proc_fatal(FATAL_PORT, 0, fn);
        }
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_effect_self_destructs_fmt, item->name);
        combat_message(g_sprintf_buf, COLOR_SELF_DESTRUCT);
    }
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
