// [DR-1.0.1 #320] game/deck's OVL24 (TA-1.0.1.10 §4.1, §4.2, §4.9, §4.11, AD-2, AD-4, AD-5, AD-10,
// AD-12, AD-21, AD-22; TA-1.0.1 §4.5's AI seam; GD-1.0.1 RL-1, RL-5, PD-15, PD-18, PD-92, §13;
// coding plan CP_320 C-1 to C-9, D-1 to D-9): the computer's choice, action and turn,
// ai_action_run, ai_weapon_choose, ai_spell_count, ai_is_attack_spell, ai_spell_choose,
// ai_action_choose with the port-only ai_action_choose_decide, and ai_turn (SJ_decomp
// src/otc/OVL24.c; docs/game/otc-fight.md "The turn: ai_turn", "Choosing", "Acting", "Quirks
// (P5.65)"), as the originals in their offset order, with the table and the strings they read.
// ai_attack_spell_memorized (OVL24:068B) has no caller and is not ported (AD-2).
#include "game/deck/deck.h"
#include "deck_internal.h"

#include "audio/audio.h"
#include "engine/mem/mem.h"
#include "engine/proc/proc.h"
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"
#include "game/world/world.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

// snprintf, memchr, memset and memcpy are bounded here; the analyzer asks for Annex K's _s forms,
// which are not portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// The original's constants (CP_320 C-2 to C-6, D-1 to D-6): the ai bits, the classes and their
// slots, the tactics, the actions, the states, the phase, the conditions and clouds, the creature
// and foe bits, the item's type and bits, the PSI slot's bit and its item, the attack slots and
// item ids, the goal search's mode, the draws, the pause, the colour, the sound and the error code.
enum {
    AI_WEAPON = 0x02,
    AI_HOLDS = 0x04,
    CLASS_CLERIC = 0x01,
    CLASS_MAGE = 0x20,
    CLERIC_SLOTS = 37,
    MAGE_SLOTS = 69,
    CURE_LIGHT = 2,
    CURE_CRITICAL = 0x1F,
    TACTIC_ACT = 0,
    TACTIC_INCAPACITATED = 1,
    TACTIC_FLEE = 2,
    TACTIC_HOLD = 3,
    ACTION_ITEM = 0,
    ACTION_ATTACK_SPELL = 1,
    ACTION_SPELL = 2,
    ACTION_CURE = 3,
    ACTION_CONFUSED = 4,
    ACTION_MELEE = 5,
    ACTION_MISSILE = 6,
    ACTION_HOLD = 7,
    ACTION_NONE = 8,
    STATE_START = 0,
    STATE_PAUSE = 1,
    STATE_WAIT = 2,
    STATE_PATH = 3,
    STATE_PATH_NEAR = 4,
    STATE_ACT = 5,
    STATE_END = 6,
    PHASE_NEXT = 5,
    COND_AFRAID = 0x08,
    COND_CONFUSED = 0x0D,
    CLOUD_SILENCE = 0x2F,
    CLOUD_SLEEP = 0x39,
    CREATURE_UNDEAD = 0x200,
    FOE_HURT = 0x800,
    ITEM_WEAPON = 0x0A,
    ITEM_PSI = 0x0D,
    USE_MISSILE = 0x01,
    TRAITS_USABLE = 0x01,
    ATTACK_PSI = 0x01,
    PSI_RANGE = 6,
    ATTACK_SLOTS = 3,
    ITEM_IDS = 16,
    MODE_HURT = 3,
    PERCENT = 100,
    INCAPACITATED_AT = 90,
    CONFUSED_ACTS_AT = 60,
    PAUSE_BASE = 150,
    PAUSE_DIVISOR = 19,
    UNCONSCIOUS_ABOVE = -10,
    COLOR_MESSAGE = 0x0F,
    SOUND_ITEM = 0x1A,
    SOUND_VOLUME = 6000,
    SOUND_PAN = 6001,
    ERROR_AI_STATE = 0x333
};

// OTC DGROUP 202C, g_ai_attack_spells: the mage spells (index + 1) the computer casts first, ended
// by 0 (CP_320 C-2).
static const uint8_t g_ai_attack_spells[25] = {1,    7,    0x0C, 0x0D, 0x0F, 0x10, 0x13, 0x18, 0x19,
                                               0x1B, 0x21, 0x23, 0x26, 0x28, 0x2A, 0x32, 0x34, 0x36,
                                               0x38, 0x39, 0x3A, 0x40, 0x41, 0x45, 0};

// OTC DGROUP 2045-2071 (OVL15's "PSI BLAST" at 1A1E stays in otc_items.c). "%s IS INCAPACITATED."
// is the incapacitated string + 4 (2053), as the original shares it (CP_320 C-2).
static const char str_ai_psi_blast[] = "PSI BLAST";                    /* 2045 */
static const char str_ai_incapacitated[] = "THE %s IS INCAPACITATED."; /* 204F */
static const char str_ai_flees[] = "%s FLEES.";                        /* 2068 */

// ------------------------------------------------------------------------------ the helpers

// A sum or product as the original's 16-bit register keeps it.
static int16_t ai_s16(int32_t v)
{
    uint16_t u = (uint16_t)((uint32_t)v & 0xFFFFu);
    return u < 0x8000u ? (int16_t)u : (int16_t)((int32_t)u - 0x10000);
}

// The original's 16-bit |v| (cwd; xor; sub): -32768 stays.
static int16_t ai_abs16(int16_t v) { return v < 0 ? ai_s16(-(int32_t)v) : v; }

// A draw of rand x 100 / 8000h, the original's LXMUL and LDIV (CP_320 D-1).
static int16_t ai_rand100(void)
{
    return (int16_t)((int32_t)brand_rand(&g_rand) * PERCENT / 0x8000);
}

// TA-1.0.1.10 AD-12 (c) (CP_306 D-7's rule; CP_320 C-5): the active's name (26 bytes) when it holds
// a NUL, else proc_fatal(FATAL_PORT, 0, "ai_turn") before its format reads past the field.
static const char *ai_name(const CHARACTER *c)
{
    if (memchr(c->name, '\0', sizeof c->name) == NULL) {
        proc_fatal(FATAL_PORT, 0, "ai_turn");
    }
    return c->name;
}

// The slot g_ai_item is filled from, which GD-1.0.1 PD-18's write tests (TA-1.0.1.10 AD-10).
static void ai_take(OtcState *s, COMBAT_ITEM *e)
{
    s->ai_item_slot = e;
    s->ai_item_source = e;
}

// GD-1.0.1 RL-5 (TA-1.0.1.10 §4.9; CP_320 D-2): the cleric scan's slot i, 0-36 of cleric_memorized
// and 37 as mage_spellbook[0], by name; the scans' indices are constants within 0-37.
static uint8_t ai_cleric_slot(const CHARACTER *c, int16_t i)
{
    return i < CLERIC_SLOTS ? c->cleric_memorized[i] : c->mage_spellbook[0];
}

// GD-1.0.1 RL-5 (TA-1.0.1.10 §4.9; CP_320 D-2): the mage scan's slot i, 0-68 of mage_memorized and
// 69 as cleric_memorized[0], by name; the scans' indices are constants within 0-69.
static uint8_t ai_mage_slot(const CHARACTER *c, int16_t i)
{
    return i < MAGE_SLOTS ? c->mage_memorized[i] : c->cleric_memorized[0];
}

// GD-1.0.1 PD-92, the chooser's half (TA-1.0.1.10 §4.9, AD-21; CP_320 D-3): spell index of the
// cleric's (is_mage 0) or the mage's list read over g_ai_item, its source cleared (AD-10), then the
// index stored in ship_hit after the read, where the original stores it before.
static void ai_spell_take(OtcState *s, int16_t is_mage, int16_t index)
{
    s->ai_item_source = NULL;
    spell_read(is_mage, index, &s->ai_item);
    // GD-1.0.1 PD-92
    s->ai_item.ship_hit = (int8_t)index;
}

// The decision's spell test (CP_320 C-3): spells counted, then, only when there are some, no
// silence (2Fh) on the active's cell, then, only then, not hurt this round (foe_bits 800h): lazily
// and in the original's order.
static bool ai_spell_ready(const AiActionChooseView *view)
{
    if (ai_spell_count(view->active) == 0) {
        return false;
    }
    const FIGURE_POS *p = view->active_pos;
    if (combat_effect_at(view->s, p->x, p->y, p->level, CLOUD_SILENCE) != 0) {
        return false;
    }
    return (view->active->foe_bits & FOE_HURT) == 0;
}

// The others' action (CP_320 C-3): a weapon 6 when missile (use bit 0), else 5; type 0 5; a usable
// item (traits bit 0) 0; anything else 5.
static uint8_t ai_item_action(const ITEM *it)
{
    if (it->type == ITEM_WEAPON) {
        return (it->use & USE_MISSILE) != 0 ? ACTION_MISSILE : ACTION_MELEE;
    }
    if (it->type == 0) {
        return ACTION_MELEE;
    }
    return (it->traits & TRAITS_USABLE) != 0 ? ACTION_ITEM : ACTION_MELEE;
}

// A member killed by its own attack (a fire shield) counted off (GD-1.0.1 §13, kept; CP_320 C-6):
// the side's level sum less its level (16-bit), alive and able - 1 (8-bit), unconscious + 1 above
// -10.
static void ai_count_off(OtcState *s, const CHARACTER *c, FIGURE *f)
{
    if (f->side == 0) {
        s->crew_levels = ai_s16((int32_t)s->crew_levels - c->level);
    } else {
        s->enemy_levels = ai_s16((int32_t)s->enemy_levels - c->level);
    }
    f->alive = (uint8_t)(f->alive - 1);
    f->able = (uint8_t)(f->able - 1);
    if (c->hp > UNCONSCIOUS_ABOVE) {
        f->unconscious = (uint8_t)(f->unconscious + 1);
    }
}

// ------------------------------------------------------------------------------ the rules

// The computer's action (ai_turn's state 5; CP_320 C-6, C-7, D-4, D-5). Member 0 of the order's
// figure read; with tactic 3 and no enemy adjacent (combat_enemy_adjacent, which sets
// adjacent_x/_y), freed and nothing more. The ATTACK_RESULT zeroed; with adjacent_x/_y within
// ai_item.range[0] of active_pos on both axes (16-bit |d|, signed) and ai_target_at finding a
// figure there: ai_face_goal, then for i below the figure's members as it was then while the
// target's members (never changed: GD-1.0.1 §13, kept) are nonzero, each member with hp above 0
// acts by ai_action: 0 item_effects_apply on the target's member 0 with sound 1Ah (sound on) and
// the active figure's side (kept: CP_317 UA-2); 1-3 ai_spell_cast; 5 and 6 combat_attack_member,
// a member killed by it counted off, the member written; 4, 7, 8 nothing. attack_result_report,
// then GD-1.0.1 PD-18 (AD-10): flags, quantity, charges and the 20 effect bytes copied into
// *ai_item_slot only for actions 0, 5 and 6 with ai_item_source the slot and not NULL. The order's
// figure through deck_order_figure (AD-12 (c)). Original: OTC ai_action_run (OVL24:0000)
void ai_action_run(void)
{
    SJ_TRACE_FN();
    OtcState *s = &g_otc;
    FIGURE *afig = deck_order_figure(s, "ai_action_run");
    CHARACTER *c = figure_member_read(s, afig, 0);
    if (s->ai_tactic == TACTIC_HOLD && combat_enemy_adjacent(s) == 0) {
        mem_free(c, NULL);
        return;
    }
    ATTACK_RESULT r;
    memset(&r, 0, sizeof r);
    int16_t dx = ai_abs16(ai_s16((int32_t)s->adjacent_x - s->active_pos->x));
    int16_t dy = ai_abs16(ai_s16((int32_t)s->adjacent_y - s->active_pos->y));
    CHARACTER *t = NULL;
    FIGURE *tfig = NULL;
    if (dx <= s->ai_item.range[0] && dy <= s->ai_item.range[0] &&
        ai_target_at(s, s->adjacent_x, s->adjacent_y, &t, &tfig) != 0) {
        ai_face_goal();
        int16_t n = (int16_t)afig->members;
        for (int16_t i = 0; i < n && tfig->members != 0;) {
            if (c->hp > 0) {
                switch (s->ai_action) {
                case ACTION_ITEM: {
                    CHARACTER *m = figure_member_read(s, tfig, 0);
                    if (g_prefs.sound != 0) {
                        mel_sound_play(SOUND_ITEM, SOUND_VOLUME, SOUND_PAN);
                    }
                    item_effects_apply(c, m, tfig, &s->ai_item, s->active_pos, afig->side);
                    mem_free(m, NULL);
                    break;
                }
                case ACTION_ATTACK_SPELL:
                case ACTION_SPELL:
                case ACTION_CURE:
                    ai_spell_cast(c, tfig, afig, i);
                    break;
                case ACTION_MELEE:
                case ACTION_MISSILE:
                    combat_attack_member(c, tfig, &s->ai_item, s->active_pos, &tfig->pos, &r);
                    if (c->hp < 1) {
                        ai_count_off(s, c, afig);
                    }
                    figure_member_write(s, c, afig, i);
                    break;
                default:
                    break;
                }
            }
            mem_free(c, NULL);
            i++;
            c = i < n ? figure_member_read(s, afig, i) : NULL;
        }
        attack_result_report(&r, &s->ai_item, afig, tfig);
        // GD-1.0.1 PD-18
        if ((s->ai_action == ACTION_ITEM || s->ai_action == ACTION_MELEE ||
             s->ai_action == ACTION_MISSILE) &&
            s->ai_item_slot != NULL && s->ai_item_source == s->ai_item_slot) {
            COMBAT_ITEM *slot = s->ai_item_slot;
            slot->flags = s->ai_item.flags;
            slot->quantity = s->ai_item.quantity;
            slot->charges = s->ai_item.charges;
            memcpy(slot->effects, s->ai_item.effects, sizeof slot->effects);
        }
        mem_free(t, NULL);
    }
    if (c != NULL) {
        mem_free(c, NULL);
    }
}

// The computer's weapon or item into s->ai_item and ai_item_slot (CP_320 C-4 to C-6, D-2, D-5):
// the order's figure, then its item lists NULL, its first at or past the side's count, or the
// active's attack_count past 3 is proc_fatal(FATAL_PORT, 0, "ai_weapon_choose") (AD-12 (c),
// combat_weapon_get's rule). An attack slot below attack_count with flags_b bit 0: ai_item zeroed,
// both names "PSI BLAST", range 6, type 0Dh, 1 attack, the slot untouched. Else, over the count of
// nonzero item_ids in the block of the figure's first member, each nonzero id read from ITEMS.ITM:
// ai_item zeroed and the slot NULL; with no items natural_attack_item; the first usable item
// (traits bit 0); else the first missile weapon (type 0Ah, use bit 0), the slot set to it, and the
// ammunition walk over the block from its start (no id test, a stack ITEM zeroed once) for one
// that fits (ammo_fits_weapon) with the weapon's attacks (8-bit, signed) at most its quantity:
// only the first missile weapon is tried and nothing is spent (GD-1.0.1 §13, kept); with none
// found, or an enemy adjacent (combat_enemy_adjacent, asked only then), the first weapon; none:
// natural_attack_item. TA-1.0.1.10 AD-10: each slot store sets ai_item_source to it, every other
// fill clears it. A rule function on s (TA-1.0.1.10 §4.11). Original: OTC ai_weapon_choose
// (OVL24:0345)
void ai_weapon_choose(OtcState *s)
{
    SJ_TRACE_FN();
    const char *fn = "ai_weapon_choose";
    ITEM ammo;
    memset(&ammo, 0, sizeof ammo);
    const FIGURE *f = deck_order_figure(s, fn);
    CHARACTER *a = s->active;
    COMBAT_ITEM **lists = f->side == 0 ? s->crew_items : s->enemy_items;
    int16_t lists_n = f->side == 0 ? s->crew_count : s->enemy_count;
    if (lists == NULL || f->first >= lists_n || a->attack_count > ATTACK_SLOTS) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    for (int16_t i = 0; i < (int16_t)a->attack_count; i++) {
        if ((a->attacks[i].flags_b & ATTACK_PSI) != 0) {
            memset(&s->ai_item, 0, sizeof s->ai_item);
            memcpy(s->ai_item.generic_name, str_ai_psi_blast, sizeof str_ai_psi_blast);
            memcpy(s->ai_item.name, str_ai_psi_blast, sizeof str_ai_psi_blast);
            s->ai_item.range[0] = PSI_RANGE;
            s->ai_item.type = ITEM_PSI;
            s->ai_item.attacks = 1;
            s->ai_item_source = NULL;
            return;
        }
    }
    COMBAT_ITEM *block = lists[f->first];
    int16_t count = 0;
    for (int16_t i = 0; i < ITEM_IDS; i++) {
        if (a->item_ids[i] != 0) {
            count++;
        }
    }
    memset(&s->ai_item, 0, sizeof s->ai_item);
    s->ai_item_slot = NULL;
    s->ai_item_source = NULL;
    if (count == 0) {
        natural_attack_item(&s->ai_item, a, 0);
        return;
    }
    bool found = false;
    for (int16_t i = 0; i < count; i++) {
        COMBAT_ITEM *e = &block[i];
        if (e->id == 0) {
            continue;
        }
        (void)combat_item_read(s, e->id, &s->ai_item);
        if ((s->ai_item.traits & TRAITS_USABLE) != 0) {
            found = true;
            ai_take(s, e);
            break;
        }
    }
    if (found) {
        return;
    }
    for (int16_t i = 0; i < count; i++) {
        COMBAT_ITEM *e = &block[i];
        if (e->id == 0) {
            continue;
        }
        (void)combat_item_read(s, e->id, &s->ai_item);
        if (s->ai_item.type != ITEM_WEAPON || (s->ai_item.use & USE_MISSILE) == 0) {
            continue;
        }
        ai_take(s, e);
        for (int16_t k = 0; k < count; k++) {
            (void)combat_item_read(s, block[k].id, &ammo);
            if (ammo_fits_weapon(&s->ai_item, &ammo) != 0 &&
                (int8_t)s->ai_item.attacks <= block[k].quantity) {
                found = true;
                ai_take(s, e);
                break;
            }
        }
        break;
    }
    if (!found || combat_enemy_adjacent(s) != 0) {
        for (int16_t i = 0; i < count; i++) {
            COMBAT_ITEM *e = &block[i];
            if (e->id == 0) {
                continue;
            }
            (void)combat_item_read(s, e->id, &s->ai_item);
            if (s->ai_item.type == ITEM_WEAPON) {
                found = true;
                ai_take(s, e);
                break;
            }
        }
    }
    if (!found) {
        s->ai_item_source = NULL;
        natural_attack_item(&s->ai_item, a, 0);
    }
}

// The spells c has ready (CP_320 D-2): nonzero cleric_memorized[0-8] for
// class_bits 1, mage_memorized[0-8] for 20h, else 0; only the first 9 are counted (GD-1.0.1 §13,
// kept). Its parameters only (TA-1.0.1.10 §4.11). Original: OTC ai_spell_count (OVL24:063A)
int16_t ai_spell_count(const CHARACTER *c)
{
    SJ_TRACE_FN();
    enum { COUNTED = 9 };
    int16_t n = 0;
    if (c->class_bits == CLASS_CLERIC) {
        for (int16_t i = 0; i < COUNTED; i++) {
            if (c->cleric_memorized[i] != 0) {
                n++;
            }
        }
    } else if (c->class_bits == CLASS_MAGE) {
        for (int16_t i = 0; i < COUNTED; i++) {
            if (c->mage_memorized[i] != 0) {
                n++;
            }
        }
    }
    return n;
}

// 1 when mage spell index + 1 is in g_ai_attack_spells (up to its 0), else 0 (CP_320 D-2). Its
// parameters only (TA-1.0.1.10 §4.11). Original: OTC ai_is_attack_spell (OVL24:06BC)
int16_t ai_is_attack_spell(int16_t index)
{
    SJ_TRACE_FN();
    for (int16_t i = 0; g_ai_attack_spells[i] != 0; i++) {
        if ((int16_t)g_ai_attack_spells[i] - 1 == index) {
            return 1;
        }
    }
    return 0;
}

// The computer's spell into s->ai_item (CP_320 C-5 to C-7, D-2, D-3). A cleric (class_bits 1):
// ai_goal_find mode 3 (a hurt figure of its side, itself among them); none (x -1): the highest
// memorized cleric spell from 37 down, action 1; one: CURE LIGHT WOUNDS (2), else CURE CRITICAL
// WOUNDS (1Fh), action 3, else the highest, action 1. Any other class, with no enemy adjacent
// (combat_enemy_adjacent): the highest memorized attack spell (ai_is_attack_spell) from 69 down,
// action 1, else the highest memorized one, action 2; with one adjacent nothing. Each spell sets
// tactic 0. The scans read 37 as mage_spellbook[0] and 69 as cleric_memorized[0], by name, and
// MUSPELL's record 69 is a short read (GD-1.0.1 RL-5). GD-1.0.1 PD-92: ship_hit the index after
// each read (TA-1.0.1.10 AD-21). A rule function on s (TA-1.0.1.10 §4.11). Original: OTC
// ai_spell_choose (OVL24:06E8)
void ai_spell_choose(OtcState *s)
{
    SJ_TRACE_FN();
    const CHARACTER *c = s->active;
    if (c->class_bits == CLASS_CLERIC) {
        int16_t x = 0;
        int16_t y = 0;
        ai_goal_find(s, &x, &y, MODE_HURT);
        if (x != -1) {
            if (c->cleric_memorized[CURE_LIGHT] != 0) {
                ai_spell_take(s, 0, CURE_LIGHT);
                s->ai_tactic = TACTIC_ACT;
                s->ai_action = ACTION_CURE;
                return;
            }
            if (c->cleric_memorized[CURE_CRITICAL] != 0) {
                ai_spell_take(s, 0, CURE_CRITICAL);
                s->ai_tactic = TACTIC_ACT;
                s->ai_action = ACTION_CURE;
                return;
            }
        }
        int16_t i = CLERIC_SLOTS;
        while (i != -1 && ai_cleric_slot(c, i) == 0) {
            i--;
        }
        if (i != -1) {
            ai_spell_take(s, 0, i);
            s->ai_action = ACTION_ATTACK_SPELL;
            s->ai_tactic = TACTIC_ACT;
        }
        return;
    }
    if (combat_enemy_adjacent(s) != 0) {
        return;
    }
    int16_t i = MAGE_SLOTS;
    while (i != -1 && (ai_mage_slot(c, i) == 0 || ai_is_attack_spell(i) == 0)) {
        i--;
    }
    if (i != -1) {
        ai_spell_take(s, 1, i);
        s->ai_action = ACTION_ATTACK_SPELL;
        s->ai_tactic = TACTIC_ACT;
        return;
    }
    i = MAGE_SLOTS;
    while (i != -1 && ai_mage_slot(c, i) == 0) {
        i--;
    }
    if (i != -1) {
        ai_spell_take(s, 1, i);
        s->ai_action = ACTION_SPELL;
        s->ai_tactic = TACTIC_ACT;
    }
}

// Port-only (TA-1.0.1.10 §4.9, AD-5; TA-1.0.1 §4.5's AI seam; CP_320 C-3, D-7): ai_action_choose's
// tactic, action and cast over the view, the original's choice after ai_weapon_choose. ai bit 1:
// tactic 0, action 6 for a missile weapon, else 5; ai bit 2: (3, 7); class 20h with a spell ready
// (ai_spell_ready): (0, 8, cast), else (0, 0) for a usable item, else (2, 8); class 1 with one: (0,
// 5, cast); otherwise tactic 0 and ai_item_action. It writes nothing through the view and draws
// nothing from rng, as the original's choice draws nothing. Untraced.
void ai_action_choose_decide(const AiActionChooseView *view, BorlandRand *rng,
                             AiActionChooseDecision *out)
{
    (void)rng;
    const CHARACTER *a = view->active;
    const ITEM *it = view->ai_item;
    out->cast = false;
    out->tactic = TACTIC_ACT;
    if ((a->ai & AI_WEAPON) != 0) {
        out->action =
            it->type == ITEM_WEAPON && (it->use & USE_MISSILE) != 0 ? ACTION_MISSILE : ACTION_MELEE;
        return;
    }
    if ((a->ai & AI_HOLDS) != 0) {
        out->tactic = TACTIC_HOLD;
        out->action = ACTION_HOLD;
        return;
    }
    if (a->class_bits == CLASS_MAGE) {
        if (ai_spell_ready(view)) {
            out->action = ACTION_NONE;
            out->cast = true;
        } else if ((it->traits & TRAITS_USABLE) != 0) {
            out->action = ACTION_ITEM;
        } else {
            out->tactic = TACTIC_FLEE;
            out->action = ACTION_NONE;
        }
        return;
    }
    if (a->class_bits == CLASS_CLERIC && ai_spell_ready(view)) {
        out->action = ACTION_MELEE;
        out->cast = true;
        return;
    }
    out->action = ai_item_action(it);
}

// The computer's choice (ai_turn's state 0; CP_320 D-7): ai_weapon_choose on g_otc, then the
// decision over the view {&g_otc, active, active_pos, &ai_item} (TA-1.0.1.10 §4.9), its tactic and
// action stored, and with cast ai_spell_choose, as the original's last step. Original: OTC
// ai_action_choose (OVL24:08CF)
void ai_action_choose(void)
{
    SJ_TRACE_FN();
    OtcState *s = &g_otc;
    ai_weapon_choose(s);
    AiActionChooseView view = {s, s->active, s->active_pos, &s->ai_item};
    AiActionChooseDecision d = {0, 0, false};
    ai_action_choose_decide(&view, &g_rand, &d);
    s->ai_tactic = d.tactic;
    s->ai_action = d.action;
    if (d.cast) {
        ai_spell_choose(s);
    }
}

// The computer's turn, one state a call (CP_320 C-5, C-6, C-9, D-6, D-9). The order's figure
// (deck_order_figure, AD-12 (c)) with able 0: phase 5. ai_state above 6: error_exit(333h). State
// 0: ai_start_x/_y the cell, the reset byte 0, ai_item_source NULL (AD-10); a cloud 39h on the cell
// and not undead (200h): tactic 1, "THE %s IS INCAPACITATED." (0Fh), state 1, next 6; else
// combat_cell_effects: none, state 3, ai_action_choose and ai_move_plan(0); confused (0Dh), a draw
// of 90 or more: incapacitated; else a second draw of 60 or more: action 4, state 3,
// ai_move_plan(0Dh), ai_weapon_choose, tactic 0; else, and afraid (8), "%s FLEES." (0Fh), action 8,
// tactic 2, state 3, ai_move_plan with the condition; any other: "%s IS INCAPACITATED." (0Fh),
// tactic 1, state 1, next 6. State 1: the pause, ai_pause_start the counter and ai_pause_until it
// + (150 - combat_delay) / 19 (16-bit, C's truncation), state 2. State 2: ai_next_state once the
// counter is above the end (unsigned) or, GD-1.0.1 PD-15 (TA-1.0.1.10 AD-22), for an end that did
// not wrap, once it is below the start, at its wrap; an end that wrapped keeps the original's test
// (GD-1.0.1 RL-6). States 3 and 4: with steps left and the goal 2 (3) or 1 (4) cells away or more
// on an axis (16-bit |d|, signed), ai_path_step, next the state, state 1; else state 1 and next 5
// for tactic 0 or 3, else 6. State 5: ai_action_run, state 1, next 6. State 6: state 0, phase 5.
// The active's name NUL-checked before each format (AD-12 (c)). Original: OTC ai_turn (OVL24:0A9F)
void ai_turn(void)
{
    SJ_TRACE_FN();
    OtcState *s = &g_otc;
    if (deck_order_figure(s, "ai_turn")->able == 0) {
        s->phase = PHASE_NEXT;
        return;
    }
    if (s->ai_state > STATE_END) {
        error_exit(ERROR_AI_STATE);
    }
    FIGURE_POS *p = s->active_pos;
    switch (s->ai_state) {
    case STATE_START:
        break;
    case STATE_PAUSE: {
        int16_t k = (int16_t)(ai_s16((int32_t)PAUSE_BASE - g_prefs.combat_delay) / PAUSE_DIVISOR);
        s->ai_pause_start = g_timer_ticks;
        s->ai_pause_until = (uint16_t)(s->ai_pause_start + (uint16_t)k);
        s->ai_state = STATE_WAIT;
        return;
    }
    case STATE_WAIT:
        // GD-1.0.1 PD-15 (AD-22)
        if (g_timer_ticks > s->ai_pause_until ||
            (s->ai_pause_until >= s->ai_pause_start && g_timer_ticks < s->ai_pause_start)) {
            s->ai_state = s->ai_next_state;
        }
        return;
    case STATE_PATH:
    case STATE_PATH_NEAR: {
        int16_t dx = ai_s16((int32_t)p->x - s->adjacent_x);
        int16_t dy = ai_s16((int32_t)p->y - s->adjacent_y);
        int16_t limit = s->ai_state == STATE_PATH ? 2 : 1;
        if (s->ai_path_step != s->ai_path_len && (ai_abs16(dx) >= limit || ai_abs16(dy) >= limit)) {
            ai_path_step();
            s->ai_next_state = s->ai_state;
            s->ai_state = STATE_PAUSE;
            return;
        }
        s->ai_state = STATE_PAUSE;
        s->ai_next_state =
            s->ai_tactic == TACTIC_ACT || s->ai_tactic == TACTIC_HOLD ? STATE_ACT : STATE_END;
        return;
    }
    case STATE_ACT:
        ai_action_run();
        s->ai_state = STATE_PAUSE;
        s->ai_next_state = STATE_END;
        return;
    default:
        s->ai_state = STATE_START;
        s->phase = PHASE_NEXT;
        return;
    }
    s->ai_start_x = p->x;
    s->ai_start_y = p->y;
    s->ai_turn_reset_byte = 0;
    s->ai_item_source = NULL;
    if (combat_effect_at(s, p->x, p->y, p->level, CLOUD_SLEEP) != 0 &&
        (s->active->creature_bits & CREATURE_UNDEAD) == 0) {
        s->ai_tactic = TACTIC_INCAPACITATED;
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_ai_incapacitated, ai_name(s->active));
        combat_message(g_sprintf_buf, COLOR_MESSAGE);
        s->ai_state = STATE_PAUSE;
        s->ai_next_state = STATE_END;
        return;
    }
    int16_t r = combat_cell_effects(p);
    if (r == 0) {
        s->ai_state = STATE_PATH;
        ai_action_choose();
        ai_move_plan(0);
        return;
    }
    bool flee = r == COND_AFRAID;
    if (r == COND_CONFUSED && ai_rand100() < INCAPACITATED_AT) {
        if (ai_rand100() >= CONFUSED_ACTS_AT) {
            s->ai_action = ACTION_CONFUSED;
            s->ai_state = STATE_PATH;
            ai_move_plan(COND_CONFUSED);
            ai_weapon_choose(s);
            s->ai_tactic = TACTIC_ACT;
            return;
        }
        flee = true;
    }
    if (flee) {
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_ai_flees, ai_name(s->active));
        combat_message(g_sprintf_buf, COLOR_MESSAGE);
        s->ai_action = ACTION_NONE;
        s->ai_tactic = TACTIC_FLEE;
        s->ai_state = STATE_PATH;
        ai_move_plan((uint8_t)r);
        return;
    }
    s->ai_tactic = TACTIC_INCAPACITATED;
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_ai_incapacitated + 4, ai_name(s->active));
    combat_message(g_sprintf_buf, COLOR_MESSAGE);
    s->ai_state = STATE_PAUSE;
    s->ai_next_state = STATE_END;
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
