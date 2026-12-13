// [DR-1.0.1 #317] game/deck's OVL17 (TA-1.0.1.10 §4.1, §4.2, §4.8, §4.11, AD-4, AD-9, AD-12;
// GD-1.0.1 RL-1, PD-59, §13; coding plan CP_317 C-2, C-4, C-5, C-7, D-1, D-2, D-7 to D-9): the
// spell records, the hammer's strike and SPELLS, spell_read, spiritual_hammer_strike and
// combat_cast_spell (SJ_decomp src/otc/OVL17.c; docs/game/otc-spells.md "SPELLS: combat_cast_spell,
// combat_spell_choose", "Quirks"), as the originals in their offset order, with the strings they
// read.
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

#include <stdint.h>
#include <stdio.h>
#include <string.h>

// snprintf and memchr are bounded here; the analyzer asks for Annex K's _s forms, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// The original's constants (CP_317 C-2, D-7 to D-9): the record size, the hammer's record, the
// casting classes, the silence, the hurt bit, the chooser's place and colour, FIRE SHIELD's two
// effects, the targeting mode of the cleric cures, the colours, the sound and the error code.
enum {
    SPELL_BYTES = 0x88,
    HAMMER_RECORD = 0x25,
    CLASS_CLERIC = 0x01,
    CLASS_PALADIN = 0x08,
    CLASS_MAGE = 0x20,
    PALADIN_MIN_LEVEL = 8,
    MAP_SILENCE = 0x2F,
    FOE_HURT = 0x800,
    CHOOSE_X = 0xB5,
    CHOOSE_Y = 0,
    COLOR_BOX = 0xB0,
    COLOR_MESSAGE = 0x0F,
    EF_FIRE_SHIELD_HEAT = 0x85,
    EF_FIRE_SHIELD_COLD = 0x94,
    MODE_OURS_UNCONSCIOUS = 5,
    SOUND_CAST = 0x1A,
    SOUND_VOLUME = 6000,
    SOUND_PAN = 6001,
    ERROR_SPELL_FILE = 0x32,
};

static const char str_muspell_itm[] = "MUSPELL.ITM";                                     /* 1A80 */
static const char str_clericsp_itm[] = "CLERICSP.ITM";                                   /* 1A8C */
static const char str_spell_read_mode[] = "r";                                           /* 1A99 */
static char str_cannot_cast_silent[] = "CANNOT CAST, IN A SILENT AREA!";                 /* 1A9B */
static const char str_cast_after_damage[] = "MAY NOT CAST SPELL AFTER TAKING DAMAGE.";   /* 1ABA */
static char str_cast_spell_title[] = "CAST SPELL";                                       /* 1AE2 */
static const char str_fire_shield_heat_fmt[] = "%s, CAST PROTECTION FROM HEAT VERSION?"; /* 1AED */
static const char str_casts_a_fmt[] = "%s CASTS A %s";                                   /* 1B14 */

// The cleric spells targeted in mode 5 (ours, unconscious too): the cures, SLOW POISON, REMOVE
// PARALYSIS, NEUTRALIZE POISON and RAISE DEAD.
static const int16_t cast_mode5_spells[] = {2, 12, 15, 17, 23, 24, 26, 31, 35};

// TA-1.0.1.10 AD-12 (c) (CP_306 D-7's rule): a name of size bytes when it holds a NUL, else
// proc_fatal(FATAL_PORT, 0, fn) before its format reads past the field.
static const char *cast_name(const char *name, size_t size, const char *fn)
{
    if (memchr(name, '\0', size) == NULL) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    return name;
}

// Record index of MUSPELL.ITM (is_mage nonzero) or CLERICSP.ITM, opened ("r") on every call
// (error_exit(32h) when missing, behind C2's FATAL_FILE: CP_317 C-5 (a)): the seek to index x 88h
// (32-bit), a read of 88h bytes over spell's own bytes through C4's codec, so a short read keeps
// the caller's bytes past the count (combat_item_read's pattern), and the close. Its parameters
// only (TA-1.0.1.10 §4.11). Original: OTC spell_read (OVL17:0000)
void spell_read(int16_t is_mage, int16_t index, ITEM *spell)
{
    SJ_TRACE_FN();
    FILEOBJ *f = file_open(is_mage == 0 ? str_clericsp_itm : str_muspell_itm, str_spell_read_mode);
    if (f == NULL) {
        error_exit(ERROR_SPELL_FILE);
    }
    uint8_t buf[SPELL_BYTES];
    world_item_write(spell, buf);
    (void)file_seek(f, (int32_t)index * SPELL_BYTES, 0);
    (void)file_read(f, buf, SPELL_BYTES);
    world_item_read(buf, spell);
    file_close(f);
}

// The strike of a SPIRITUAL HAMMER (CP_317 D-8): CLERICSP.ITM record 37, the target in its
// item_target_mode and range[0]; chosen: item_effects_apply(g_otc.active, the target, its figure,
// the record, g_otc.active_pos, 0). The target copy freed (NULL after a cancel:
// combat_target_select clears it). Condition 3Dh stays. Original: OTC spiritual_hammer_strike
// (OVL17:009F)
void spiritual_hammer_strike(void)
{
    SJ_TRACE_FN();
    ITEM spell;
    memset(&spell, 0, sizeof spell);
    spell_read(0, HAMMER_RECORD, &spell);
    CHARACTER *t = NULL;
    FIGURE *tfig = NULL;
    if (combat_target_select(item_target_mode(&spell), spell.range[0], &t, &tfig) != 0) {
        item_effects_apply(g_otc.active, t, tfig, &spell, g_otc.active_pos, 0);
    }
    mem_free(t, NULL);
}

// SPELLS (CP_317 D-9; otc-spells.md "SPELLS"): the first member of the order figure with
// class_bits 1, 20h, or 8 above level 8 casts (mage spells for 20h), each other copy freed. A
// silence (2Fh) at the active position's cell and level: the caster freed, "CANNOT CAST, IN A
// SILENT AREA!" (0Fh), the caster flag returned (the turn lost: §13). A caster with foe_bits 800h:
// "MAY NOT CAST SPELL AFTER TAKING DAMAGE." (B0h), 0. combat_spell_choose(caster, "CAST SPELL", 0,
// B5h, 0, B0h); a spell: its memorized count - 1 and the caster written whole (OVL17:02E9), the
// AD-9 base copied there; spell_read; FIRE SHIELD's "%s, CAST PROTECTION FROM HEAT VERSION?" (no:
// effect 94h); the target in item_target_mode, mode 5 for the cleric spells 2, 12, 15, 17, 23, 24,
// 26, 31, 35; chosen: "%s CASTS A %s" (g_otc.active's name: §13, kept; 0Fh), sound 1Ah with the
// sound on, item_effects_apply, and GD-1.0.1 PD-59: the caster written merged against the base
// (OVL17:0424). The target freed; then the dispatcher reset and the panel redrawn in the current
// colours (§13). The caster freed; 1 when a spell was chosen (spent even when the target was
// cancelled: §13). The caster pointer starts NULL (AD-12 (d)); a name with no NUL is
// proc_fatal(FATAL_PORT, 0, "combat_cast_spell") before its format. Original: OTC
// combat_cast_spell (OVL17:0131)
int16_t combat_cast_spell(void)
{
    SJ_TRACE_FN();
    const char *fn = "combat_cast_spell";
    int16_t index = -1;
    int16_t have_caster = 0;
    int16_t is_mage = 0;
    int16_t member = 0;
    CHARACTER *caster = NULL;
    FIGURE *fig = deck_order_figure(&g_otc, fn);
    for (int16_t i = 0; i < fig->members; i++) {
        caster = figure_member_read(&g_otc, fig, i);
        if (caster->class_bits == CLASS_CLERIC || caster->class_bits == CLASS_MAGE ||
            (caster->class_bits == CLASS_PALADIN && caster->level > PALADIN_MIN_LEVEL)) {
            is_mage = caster->class_bits == CLASS_MAGE ? 1 : 0;
            have_caster = 1;
            member = i;
            break;
        }
        mem_free(caster, NULL);
        caster = NULL;
    }
    const FIGURE_POS *pos = g_otc.active_pos;
    if (combat_effect_at(&g_otc, pos->x, pos->y, pos->level, MAP_SILENCE) != 0) {
        mem_free(caster, NULL);
        combat_message(str_cannot_cast_silent, COLOR_MESSAGE);
        return have_caster;
    }
    if (have_caster != 0 && (caster->foe_bits & FOE_HURT) != 0) {
        mem_free(caster, NULL);
        gui_message_box(str_cast_after_damage, COLOR_BOX, 0, 0);
        return 0;
    }
    if (have_caster != 0) {
        index = combat_spell_choose(caster, str_cast_spell_title, 0, CHOOSE_X, CHOOSE_Y, COLOR_BOX);
        if (index != -1) {
            if (is_mage == 0) {
                caster->cleric_memorized[index] = (uint8_t)(caster->cleric_memorized[index] - 1);
            } else {
                caster->mage_memorized[index] = (uint8_t)(caster->mage_memorized[index] - 1);
            }
            figure_member_write(&g_otc, caster, fig, member);
            CHARACTER base = *caster; // GD-1.0.1 PD-59: the record as written at OVL17:02E9
            ITEM spell;
            memset(&spell, 0, sizeof spell);
            spell_read(is_mage, index, &spell);
            if (spell.effects[0].effect == EF_FIRE_SHIELD_HEAT) {
                snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_fire_shield_heat_fmt,
                         cast_name(caster->name, sizeof caster->name, fn));
                if (gui_confirm_box(g_sprintf_buf, COLOR_BOX) == 0) {
                    spell.effects[0].effect = EF_FIRE_SHIELD_COLD;
                }
            }
            int16_t mode = item_target_mode(&spell);
            if (is_mage == 0) {
                for (size_t k = 0; k < sizeof cast_mode5_spells / sizeof cast_mode5_spells[0];
                     k++) {
                    if (index == cast_mode5_spells[k]) {
                        mode = MODE_OURS_UNCONSCIOUS;
                    }
                }
            }
            CHARACTER *t = NULL;
            FIGURE *tfig = NULL;
            if (combat_target_select(mode, spell.range[0], &t, &tfig) != 0) {
                snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_casts_a_fmt,
                         cast_name(g_otc.active->name, sizeof g_otc.active->name, fn),
                         cast_name(spell.name, sizeof spell.name, fn));
                combat_message(g_sprintf_buf, COLOR_MESSAGE);
                if (g_prefs.sound != 0) {
                    mel_sound_play(SOUND_CAST, SOUND_VOLUME, SOUND_PAN);
                }
                item_effects_apply(caster, t, tfig, &spell, g_otc.active_pos, 0);
                deck_member_write_merged(&g_otc, caster, &base, fig, member); // GD-1.0.1 PD-59
            }
            mem_free(t, NULL);
        }
        gui_dispatch(g_otc.panel, NULL, NULL, -1);
        mouse_hide();
        deck_combat_panel_draw(g_otc.panel);
        mouse_show();
    }
    mem_free(caster, NULL);
    return index != -1 ? 1 : 0;
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
