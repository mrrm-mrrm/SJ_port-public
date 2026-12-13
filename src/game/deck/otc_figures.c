// [DR-1.0.1 #316] game/deck's OVL07 (TA-1.0.1.10 §4.1, §4.2, §4.8, §4.11, AD-4, AD-12; GD-1.0.1
// RL-1, RL-6, PD-90, §13; coding plan CP_316 C-2, C-7, D-1 to D-6): spell damage, healing and
// conditions on a figure's members and the alignment's name, figure_spell_damage,
// figure_hp_adjust, figure_condition_add, figure_condition_remove and char_alignment_name
// (SJ_decomp src/otc/OVL07.c; docs/game/otc-spells.md "Damage, healing and conditions on figures:
// OVL07 (P5.68)", "Quirks (P5.68)"), as the original in its offset order, with the strings they
// read. The members go through C4's character codec (CP_308 D-5's rule).
#include "game/deck/deck.h"
#include "deck_internal.h"

#include "engine/files/files.h"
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

// snprintf, memchr, memcpy and memset are bounded here; the analyzer asks for Annex K's _s
// forms, which are not portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// The original's constants (CP_316 C-2, D-1): the flags, the kinds, the conditions, the immunity
// and resistance bits, the globe's spell levels, the colour, the hit points, the crew files'
// offset and the error codes.
enum {
    FLAG_ONE_MEMBER = 0x01,
    FLAG_NO_SAVE = 0x02,
    KIND_FIRE = 0,
    KIND_ELECTRIC = 1,
    KIND_ACID = 4,
    KIND_COLD = 5,
    KIND_POISON = 7,
    KINDS = 8,
    COND_UNSAVED_DOUBLES = 0x19,
    COND_SAVED_ZEROES = 0x1A,
    COND_MINOR_GLOBE = 0x20,
    COND_HALVES_KIND_5 = 0x2B,
    COND_HALVES_KIND_0 = 0x2C,
    IMMUNE_KIND_0 = 0x80,
    IMMUNE_KIND_5 = 0x100,
    IMMUNE_KIND_1 = 0x400,
    IMMUNE_KIND_4 = 0x800,
    IMMUNE_KIND_7 = 0x4000,
    IMMUNE_HALVES_KIND_1 = 0xFFE0,
    RESIST_HALVES_KIND_1 = 0x1FF,
    IMMUNE_HALVES_KIND_5 = 0xFFF0,
    RESIST_HALVES_KIND_5 = 0xFF,
    FOE_SPELL_HIT = 0x800,
    GLOBE_LEVELS = 4,
    SAVE_DIE = 20,
    MR_DIE = 100,
    COLOR_MESSAGE = 0x0F,
    HP_SLAIN = -10,
    HP_HEALABLE = -8,
    FMT_NO_THE = 4,
    OPCREW_COUNT_WORD = 2,
    ERROR_CONDITION_ADD = 0x190,
    ERROR_CONDITION_REMOVE = 0x1B3
};

// [DR-1.0.1 #316] The alignments' codes (CP_316 C-2): the nine the table names.
enum {
    ALIGN_LAWFUL_GOOD = 0x09,
    ALIGN_NEUTRAL_GOOD = 0x0A,
    ALIGN_CHAOTIC_GOOD = 0x0C,
    ALIGN_LAWFUL_NEUTRAL = 0x11,
    ALIGN_TRUE_NEUTRAL = 0x12,
    ALIGN_CHAOTIC_NEUTRAL = 0x14,
    ALIGN_LAWFUL_EVIL = 0x21,
    ALIGN_NEUTRAL_EVIL = 0x22,
    ALIGN_CHAOTIC_EVIL = 0x24
};

// OTC DGROUP 0E22-0EF3 (CP_316 C-2, D-1): figure_hp_adjust's five formats (the killed and damaged
// ones read from + 4, without "THE ", for our side) and the nine alignments.
static const char str_fig_healed_fmt[] = "%s IS HEALED FOR %d.";       /* 0E22 */
static const char str_fig_revived_fmt[] = "%s IS REVIVED.";            /* 0E37 */
static const char str_fig_unaffected_fmt[] = "THE %s IS UNAFFECTED.";  /* 0E46 */
static const char str_fig_killed_fmt[] = "THE %s IS KILLED.";          /* 0E5C */
static const char str_fig_damaged_fmt[] = "THE %s IS DAMAGED FOR %d."; /* 0E6E */
static const char str_align_lawful_good[] = "LAWFUL GOOD";             /* 0E88 */
static const char str_align_lawful_neutral[] = "LAWFUL NEUTRAL";       /* 0E94 */
static const char str_align_lawful_evil[] = "LAWFUL EVIL";             /* 0EA3 */
static const char str_align_neutral_good[] = "NEUTRAL GOOD";           /* 0EAF */
static const char str_align_true_neutral[] = "TRUE NEUTRAL";           /* 0EBC */
static const char str_align_neutral_evil[] = "NEUTRAL EVIL";           /* 0EC9 */
static const char str_align_chaotic_good[] = "CHAOTIC GOOD";           /* 0ED6 */
static const char str_align_chaotic_neutral[] = "CHAOTIC NEUTRAL";     /* 0EE3 */
static const char str_align_chaotic_evil[] = "CHAOTIC EVIL";           /* 0EF3 */

// ------------------------------------------------------------------------------ the records

// The figure's crew file (CP_316 D-2; otc_move.c's member_file): BOARD.CRW at 0 for side 0, else
// OPCREW.CRW after its count word.
static FILEOBJ *fig_file(const OtcState *s, const FIGURE *fig, int32_t *offset)
{
    if (fig->side == 0) {
        *offset = 0;
        return s->board_file;
    }
    *offset = OPCREW_COUNT_WORD;
    return s->opcrew_file;
}

// The position of record first + m, the sum a 16-bit word sign-extended, in 32 bits (record 126
// on lies past 64 KB; otc_move.c's member_position).
static int32_t fig_position(const FIGURE *fig, int16_t m, int32_t offset)
{
    return (int32_t)(int16_t)(fig->first + m) * CHARACTER_SIZE + offset;
}

// The record at pos through the codec, a 20Ch buffer zeroed first so that a short read leaves
// zeros (CP_308 D-5's rule).
static void fig_read(FILEOBJ *f, int32_t pos, CHARACTER *c)
{
    uint8_t rec[CHARACTER_SIZE];
    memset(rec, 0, sizeof rec);
    (void)file_seek(f, pos, 0);
    (void)file_read(f, rec, CHARACTER_SIZE);
    world_character_read(rec, c);
}

// c through the codec at pos.
static void fig_write(FILEOBJ *f, int32_t pos, const CHARACTER *c)
{
    uint8_t rec[CHARACTER_SIZE];
    memset(rec, 0, sizeof rec);
    world_character_write(c, rec);
    (void)file_seek(f, pos, 0);
    (void)file_write(f, rec, CHARACTER_SIZE);
}

// A sum or product as the original's 16-bit register keeps it.
static int16_t fig_s16(int32_t v)
{
    uint16_t u = (uint16_t)((uint32_t)v & 0xFFFFu);
    return u < 0x8000u ? (int16_t)u : (int16_t)((int32_t)u - 0x10000);
}

// A draw of g_rand x sides / 8000h, the original's rand() * n / 8000h (CP_316 D-2).
static int16_t fig_rand(int16_t sides)
{
    return (int16_t)((int32_t)brand_rand(&g_rand) * sides / 0x8000);
}

// TA-1.0.1.10 AD-12 (c) (CP_306 D-7's rule; CP_316 C-7, D-2): c's name when it holds a NUL in its
// 26 bytes, else proc_fatal(FATAL_PORT, 0, fn) before a format reads past the field.
static const char *fig_name(const CHARACTER *c, const char *fn)
{
    if (memchr(c->name, '\0', sizeof c->name) == NULL) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    return c->name;
}

// The figure's first member and the count of members the loops visit (CP_316 C-2): with
// FLAG_ONE_MEMBER figure_target_member's pick, count 1 (false when it finds none); else member 0
// through figure_member_read, count members. The record is copied to c and the block freed.
static bool fig_first(FIGURE *fig, uint16_t flags, CHARACTER *c, int16_t *m, int16_t *count)
{
    CHARACTER *block = NULL;
    *count = (int16_t)fig->members;
    if ((flags & FLAG_ONE_MEMBER) == 0) {
        block = figure_member_read(&g_otc, fig, 0);
        *m = 0;
    } else {
        block = figure_target_member(&g_otc, fig, m, &g_rand);
        if (block == NULL) {
            return false;
        }
        *count = 1;
    }
    memcpy(c, block, sizeof *c);
    mem_free(block, NULL);
    return true;
}

// The member written at first + m, then m + 1, and while m < count the next record read into c
// (CP_316 C-2's write).
static void fig_next(FILEOBJ *f, const FIGURE *fig, int32_t offset, CHARACTER *c, int16_t *m,
                     int16_t count)
{
    fig_write(f, fig_position(fig, *m, offset), c);
    *m = (int16_t)(*m + 1);
    if (*m < count) {
        fig_read(f, fig_position(fig, *m, offset), c);
    }
}

// The side's level sum less a dead member's level, 16-bit (the original's sub).
static void fig_levels_less(const FIGURE *fig, uint8_t level)
{
    if (fig->side == 0) {
        g_otc.crew_levels = fig_s16((int32_t)g_otc.crew_levels - level);
    } else {
        g_otc.enemy_levels = fig_s16((int32_t)g_otc.enemy_levels - level);
    }
}

// The kind's rules, inside the save branch only (CP_316 C-2's table; GD-1.0.1 §13 line 572, kept:
// a member with FLAG_NO_SAVE meets none of them, and both FIRE SHIELDs act alike on kinds 0 and 5).
static int16_t fig_kind_rules(const CHARACTER *c, int16_t kind, bool saved, int16_t d)
{
    switch (kind) {
    case KIND_FIRE:
    case KIND_COLD:
        if (char_has_condition(c, kind == KIND_FIRE ? COND_HALVES_KIND_0 : COND_HALVES_KIND_5) !=
            0) {
            d = (int16_t)(d / 2);
        }
        if (saved && char_has_condition(c, COND_SAVED_ZEROES) != 0) {
            d = 0;
        }
        if (!saved && char_has_condition(c, COND_UNSAVED_DOUBLES) != 0) {
            d = fig_s16((int32_t)d * 2);
        }
        if (kind == KIND_FIRE) {
            if ((c->immunity & IMMUNE_KIND_0) != 0) {
                d = 0;
            }
        } else {
            if ((c->immunity & IMMUNE_KIND_5) != 0) {
                d = 0;
            }
            if ((c->immunity & IMMUNE_HALVES_KIND_5) != 0 ||
                (c->resistance & RESIST_HALVES_KIND_5) != 0) {
                d = (int16_t)(d / 2);
            }
        }
        break;
    case KIND_ELECTRIC:
        if ((c->immunity & IMMUNE_KIND_1) != 0) {
            d = 0;
        }
        if ((c->immunity & IMMUNE_HALVES_KIND_1) != 0 ||
            (c->resistance & RESIST_HALVES_KIND_1) != 0) {
            d = (int16_t)(d / 2);
        }
        break;
    case KIND_ACID:
        if ((c->immunity & IMMUNE_KIND_4) != 0) {
            d = 0;
        }
        break;
    case KIND_POISON:
        if ((c->immunity & IMMUNE_KIND_7) != 0) {
            d = 0;
        }
        break;
    default:
        break;
    }
    return d;
}

// ------------------------------------------------------------------------------ OVL07

// [DR-1.0.1 #316] Spell damage on a figure (CP_316 C-2, D-3): the side's crew file; with flags
// bit 0 figure_target_member's member, count 1 (none: 0, no report), else from member 0, count
// members; the first record copied and its block freed. Each turn, until count turns or alive 0:
// hp below 1 is written as it is; magic resistance (a rand(100) draw below it) counts resisted and
// tries the same member again with no write (§13 line 573, kept); else without flags bit 1 a save
// (rand(20) at or above char_save_number(c, category, kind, spell_level)) halves the damage (C's
// division, the original's idiv), and only then the kind's rules (unsigned kind below 8; §13 line
// 572, kept); a minor globe (20h) stops spell levels below 4. The damage is summed (16-bit), taken
// off hp, and nonzero sets foe_bits 800h; hp below 1 is a kill: the level off the side's sum, the
// 32-bit xp_value added, alive and able - 1, unconscious + 1 above -10; else injured. Each member
// is written at first + m and the next read while m < count. spell_result_report(killed, injured,
// resisted, total, the last record, fig); returns the 32-bit experience. Original: OTC
// figure_spell_damage (OVL07:0000)
int32_t figure_spell_damage(FIGURE *fig, int16_t damage, int16_t category, int16_t kind,
                            uint16_t flags, int16_t spell_level)
{
    SJ_TRACE_FN();
    uint32_t xp = 0;
    int32_t offset = 0;
    FILEOBJ *f = fig_file(&g_otc, fig, &offset);
    CHARACTER c;
    int16_t m = 0;
    int16_t count = 0;
    if (!fig_first(fig, flags, &c, &m, &count)) {
        return 0;
    }
    int16_t resisted = 0;
    int16_t total = 0;
    int16_t injured = 0;
    int16_t killed = 0;
    for (int16_t i = 0;; i++) {
        if (i >= count || fig->alive == 0) {
            spell_result_report(killed, injured, resisted, total, &c, fig);
            return (int32_t)xp;
        }
        if (c.hp >= 1) {
            if (c.magic_resistance != 0 && fig_rand(MR_DIE) < (int16_t)c.magic_resistance) {
                resisted = (int16_t)(resisted + 1);
                continue;
            }
            int16_t d = damage;
            if ((flags & FLAG_NO_SAVE) == 0) {
                int16_t n = char_save_number(&c, category, kind, spell_level);
                bool saved = n <= fig_rand(SAVE_DIE);
                if (saved) {
                    d = (int16_t)(damage / 2);
                }
                if ((uint16_t)kind < KINDS) {
                    d = fig_kind_rules(&c, kind, saved, d);
                }
            }
            if (spell_level < GLOBE_LEVELS && char_has_condition(&c, COND_MINOR_GLOBE) != 0) {
                d = 0;
            }
            total = fig_s16((int32_t)total + d);
            c.hp = fig_s16((int32_t)c.hp - d);
            if (d != 0) {
                c.foe_bits = (uint16_t)(c.foe_bits | FOE_SPELL_HIT);
            }
            if (c.hp < 1) {
                fig_levels_less(fig, c.level);
                xp += (uint32_t)c.xp_value;
                fig->alive = (uint8_t)(fig->alive - 1);
                fig->able = (uint8_t)(fig->able - 1);
                if (c.hp > HP_SLAIN) {
                    fig->unconscious = (uint8_t)(fig->unconscious + 1);
                }
                killed = (int16_t)(killed + 1);
            } else {
                injured = (int16_t)(injured + 1);
            }
        }
        fig_next(f, fig, offset, &c, &m, count);
    }
}

// [DR-1.0.1 #316] Heals (amount > 0) or hurts a figure (CP_316 C-2, D-4): the same selection
// (none: return). Each turn while i < count, with no alive test: hp below -8 is written as it is
// (§13 line 574, kept: members at -9 are skipped). Healing (the original's hp above -10 test,
// always true there, dropped): hp + amount (16-bit) capped at hp_max,
// "%s IS HEALED FOR %d." with the amount; from below 1 to above 0 "%s IS REVIVED.", alive and able
// + 1, unconscious - 1. Hurting: magic resistance (a rand(100) draw below it) is "THE %s IS
// UNAFFECTED." and the same member tried again with no write; else hp above 0 takes the amount: a
// result below 0 is the death sound (the record as it stands), hp 0, the level off the side's
// sum, alive and able - 1, unconscious + 1 and "THE %s IS KILLED."; a result of 0 or more "THE %s
// IS DAMAGED FOR %d." with -amount (so a member left at 0 stays counted alive: §13 line 574,
// kept); our side's two without "THE ". Messages in 0Fh through g_sprintf_buf; a name with no NUL
// in its 26 bytes is proc_fatal(FATAL_PORT, 0, "figure_hp_adjust") before its format (AD-12 (c)).
// No experience. Original: OTC figure_hp_adjust (OVL07:0492)
void figure_hp_adjust(FIGURE *fig, int16_t amount, uint16_t flags)
{
    SJ_TRACE_FN();
    const char *fn = "figure_hp_adjust";
    int32_t offset = 0;
    FILEOBJ *f = fig_file(&g_otc, fig, &offset);
    CHARACTER c;
    int16_t m = 0;
    int16_t count = 0;
    if (!fig_first(fig, flags, &c, &m, &count)) {
        return;
    }
    for (int16_t i = 0; i < count; i++) {
        if (c.hp >= HP_HEALABLE) {
            if (amount > 0) {
                int16_t old = c.hp;
                c.hp = fig_s16((int32_t)c.hp + amount);
                if (c.hp_max < c.hp) {
                    c.hp = c.hp_max;
                }
                snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_fig_healed_fmt, fig_name(&c, fn),
                         (int)amount);
                combat_message(g_sprintf_buf, COLOR_MESSAGE);
                if (old < 1 && c.hp > 0) {
                    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_fig_revived_fmt,
                             fig_name(&c, fn));
                    combat_message(g_sprintf_buf, COLOR_MESSAGE);
                    fig->alive = (uint8_t)(fig->alive + 1);
                    fig->able = (uint8_t)(fig->able + 1);
                    fig->unconscious = (uint8_t)(fig->unconscious - 1);
                }
            } else {
                if (c.magic_resistance != 0 && fig_rand(MR_DIE) < (int16_t)c.magic_resistance) {
                    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_fig_unaffected_fmt,
                             fig_name(&c, fn));
                    combat_message(g_sprintf_buf, COLOR_MESSAGE);
                    continue;
                }
                if (c.hp > 0) {
                    c.hp = fig_s16((int32_t)c.hp + amount);
                    const char *fmt = NULL;
                    if (c.hp < 0) {
                        combat_death_sound(&c);
                        c.hp = 0;
                        fig_levels_less(fig, c.level);
                        fig->alive = (uint8_t)(fig->alive - 1);
                        fig->able = (uint8_t)(fig->able - 1);
                        fig->unconscious = (uint8_t)(fig->unconscious + 1);
                        fmt = str_fig_killed_fmt;
                    } else {
                        fmt = str_fig_damaged_fmt;
                    }
                    if (fig->side == 0) {
                        fmt += FMT_NO_THE;
                    }
                    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, fmt, fig_name(&c, fn),
                             (int)fig_s16(-(int32_t)amount));
                    combat_message(g_sprintf_buf, COLOR_MESSAGE);
                }
            }
        }
        fig_next(f, fig, offset, &c, &m, count);
    }
}

// [DR-1.0.1 #316] char_condition_add(member, condition, (uint8_t)rounds) on every member of the
// figure, dead ones too, each record read and written through the codec (CP_316 C-2, D-5); the
// side's file NULL is error_exit(190h), the original's. A rule function on s (TA-1.0.1.10 §4.11).
// Original: OTC figure_condition_add (OVL07:0849)
void figure_condition_add(const OtcState *s, FIGURE *fig, int16_t condition, int16_t rounds)
{
    SJ_TRACE_FN();
    int32_t offset = 0;
    FILEOBJ *f = fig_file(s, fig, &offset);
    if (f == NULL) {
        error_exit(ERROR_CONDITION_ADD);
    }
    for (int16_t i = 0; i < (int16_t)fig->members; i++) {
        CHARACTER c;
        fig_read(f, fig_position(fig, i, offset), &c);
        char_condition_add(&c, condition, (uint8_t)rounds);
        fig_write(f, fig_position(fig, i, offset), &c);
    }
}

// [DR-1.0.1 #316] char_condition_clear(member, condition) on every member of the figure through
// the codec (CP_316 C-2, D-5); the side's file NULL is error_exit(1B3h), the original's. A rule
// function on s (TA-1.0.1.10 §4.11). Original: OTC figure_condition_remove (OVL07:0969)
void figure_condition_remove(const OtcState *s, FIGURE *fig, int16_t condition)
{
    SJ_TRACE_FN();
    int32_t offset = 0;
    FILEOBJ *f = fig_file(s, fig, &offset);
    if (f == NULL) {
        error_exit(ERROR_CONDITION_REMOVE);
    }
    for (int16_t i = 0; i < (int16_t)fig->members; i++) {
        CHARACTER c;
        fig_read(f, fig_position(fig, i, offset), &c);
        char_condition_clear(&c, condition);
        fig_write(f, fig_position(fig, i, offset), &c);
    }
}

// [DR-1.0.1 #316] The full name of c's alignment copied into buf for the nine codes 9, 0Ah, 0Ch,
// 11h, 12h, 14h, 21h, 22h and 24h; any other leaves buf unchanged, as the original's jump table
// (CP_316 C-2, D-6). Returns buf. A rule function on its parameters (TA-1.0.1.10 §4.11). Original:
// OTC char_alignment_name (OVL07:0A86)
char *char_alignment_name(CHARACTER *c, char *buf)
{
    SJ_TRACE_FN();
    const char *name = NULL;
    switch (c->alignment) {
    case ALIGN_LAWFUL_GOOD:
        name = str_align_lawful_good;
        break;
    case ALIGN_NEUTRAL_GOOD:
        name = str_align_neutral_good;
        break;
    case ALIGN_CHAOTIC_GOOD:
        name = str_align_chaotic_good;
        break;
    case ALIGN_LAWFUL_NEUTRAL:
        name = str_align_lawful_neutral;
        break;
    case ALIGN_TRUE_NEUTRAL:
        name = str_align_true_neutral;
        break;
    case ALIGN_CHAOTIC_NEUTRAL:
        name = str_align_chaotic_neutral;
        break;
    case ALIGN_LAWFUL_EVIL:
        name = str_align_lawful_evil;
        break;
    case ALIGN_NEUTRAL_EVIL:
        name = str_align_neutral_evil;
        break;
    case ALIGN_CHAOTIC_EVIL:
        name = str_align_chaotic_evil;
        break;
    default:
        break;
    }
    if (name != NULL) {
        memcpy(buf, name, strlen(name) + 1);
    }
    return buf;
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
