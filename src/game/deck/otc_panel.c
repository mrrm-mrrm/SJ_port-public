// [DR-1.0.1 #306] game/deck's panel and messages (TA-1.0.1.10 §4.1, §4.5, AD-6, AD-11, AD-12,
// AD-13; coding plan CP_306 D-1 to D-9): the message box and its wait (GD-1.0.1 PD-15), the split
// of a long message, OTC's combat_panel_draw (static under the original's name) with its port-only
// forwarder deck_combat_panel_draw, the locked door's box, the status panel and its condition
// line, the main buttons and the click's key, and OVL12's enemy line, squad screen and spell
// report (SJ_decomp src/otc/CODE_04E2.c, src/otc/OVL12.c; docs/game/otc-fight.md "Messages", "The
// status panel (P5.62)", "Quirks (part 1)"; docs/game/otc-attacks.md "The spell damage report
// (P5.65)"), as the original in its order, with the strings they read.
#include "game/deck/deck.h"
#include "deck_internal.h"

#include "audio/audio.h"
#include "engine/draw/draw.h"
#include "engine/files/files.h"
#include "engine/gui/gui.h"
#include "engine/input/input.h"
#include "engine/mem/mem.h"
#include "engine/proc/proc.h"
#include "engine/text/text.h"
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"
#include "game/world/world.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

// snprintf, memcpy, memset and memchr are bounded here; the analyzer asks for Annex K's _s forms,
// which are not portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// The original's constants (CP_306 C-2): the error code, the message box, the wait's divisor, the
// split's width, the sounds, the colours, the panel's places, the buttons, the conditions, the
// keys and the event types.
enum {
    ERROR_PANEL_OPOH = 0x242,
    MSG_X1 = 8,
    MSG_Y1 = 0xA0,
    MSG_X2 = 0x137,
    MSG_Y2 = 0xC0,
    MSG_SCROLL_Y1 = 0x9F,
    MSG_TEXT_X = 0x0B,
    MSG_DELAY_DIVISOR = 9,
    MSG_WIDTH = 300,
    PHASE_WALK = 0x32,
    PHASE_LOCK_PICKED = 5,
    PHASE_DOOR_FAILED = 3,
    SOUND_VOLUME = 6000,
    SOUND_PAN = 6001,
    SOUND_LOCK_PICKED = 0x14,
    SOUND_BOUNCE = 0x15,
    SOUND_SMASHED = 0x16,
    SOUND_DYING = 0x0B,
    SOUND_UNDEAD = 0x11,
    CREATURE_UNDEAD = 0x200,
    PANEL_X = 0xB6,
    COLOR_MESSAGE = 0x0F,
    COLOR_BOX_TEXT = 0xB0,
    COLOR_KILLED = 0xE0,
    COLOR_INJURED = 0x0E,
    BUTTON_GROUP = 0x3EB,
    BUTTON_W = 30,
    BUTTON_H = 15,
    BUTTON_NOT_DEFAULT = 8,
    PANEL_STYLE_FLAGS = 0x40,
    BTN_UNLOCK = 0x14,
    BTN_SMASH = 0x15,
    BTN_LEAVE = 0x16,
    BTN_OK = 0x14,
    BTN_ATTACK = 0x14,
    BTN_SPELLS = 0x1A,
    BTN_TURN_UNDEAD = 0x1B,
    BTN_UNDO = 0x1E,
    BTN_DELAY = 0x1F,
    BTN_GUARD = 0x20,
    CLASS_CLERIC = 0x01,
    CLASS_PALADIN = 0x08,
    CLASS_MAGE = 0x20,
    CLASS_THIEF = 0x40,
    CELL_LOCKED = 0x10,
    DOOR_DEX_BASE = 16,
    DOOR_CHANCE = 15,
    DOOR_CHANCE_FLOOR = 10,
    COND_POISONED = 4,
    COND_ILL = 5,
    COND_INVISIBLE = 6,
    COND_SLEEP = 0x0A,
    COND_BLESS = 0x0B,
    COND_DETECT_EVIL = 0x12,
    COND_DETECT_UNDEAD = 0x15,
    COND_FIRE_SHIELD = 0x19,
    COND_FIRE_SHIELD_2 = 0x1A,
    COND_HASTE = 0x1D,
    COND_HELD = 0x1E,
    COND_BLESS_2 = 0x29,
    COND_SLOW = 0x30,
    COND_MIRROR_IMAGE = 0x3B,
    ALIGN_EVIL = 0x20,
    STATUS_WIDTH = 90,
    STATUS_DEAD = -10,
    RACES = 7,
    BAR_GREEN = 2,
    BAR_YELLOW = 0x0E,
    BAR_RED = 4,
    BAR_GREEN_ABOVE = 30,
    BAR_YELLOW_ABOVE = 15,
    STATUS_BAR_W = 70,
    SQUAD_BAR_W = 60,
    STATUS_X = 188,
    VIEW_X1 = 7,
    VIEW_X2 = 0xB0,
    VIEW_Y1 = 6,
    VIEW_Y2 = 0x97,
    VIEW_ORIGIN = 8,
    CELL_PX = 24,
    KEY_ESC = 0x1B,
    EV_RIGHT_RELEASE = 4,
    EV_KEY = 6,
    KEY_HOME = -0x47,
    KEY_UP = -0x48,
    KEY_PGUP = -0x49,
    KEY_LEFT = -0x4B,
    KEY_RIGHT = -0x4D,
    KEY_END = -0x4F,
    KEY_DOWN = -0x50,
    KEY_PGDN = -0x51
};

// OTC DGROUP 0111-0189: the panel's image and the door's box (src/otc/CODE_04E2.c).
static const char str_panel_opoh[] = "opoh";                                   /* 0111 */
static const char str_door_is_locked[] = "DOOR IS LOCKED!";                    /* 0116 */
static const char str_door_unlock[] = "^UNLOCK";                               /* 0126 */
static const char str_door_smash[] = "^SMASH";                                 /* 012E */
static const char str_door_leave[] = "^LEAVE";                                 /* 0135 */
static const char str_door_picked[] = "YOU PICK THE LOCK!";                    /* 013C */
static const char str_door_pick_failed[] = "YOU ARE UNABLE TO PICK THE LOCK."; /* 014F */
static const char str_door_smashed[] = "YOU SMASH OPEN THE DOOR!";             /* 0170 */
static const char str_door_bounce[] = "YOU BOUNCE OFF THE DOOR!";              /* 0189 */

// OTC DGROUP 026B-0314: the condition words and the status panel. "NEAR DEATH" (02B5) is not
// ported: its branch is dead (D-6).
static const char str_status_pois[] = "POIS ";             /* 026B */
static const char str_status_ill[] = "ILL ";               /* 0271 */
static const char str_status_held[] = "HELD ";             /* 0276 */
static const char str_status_slept[] = "SLEPT ";           /* 027C */
static const char str_status_slowed[] = "SLOWED ";         /* 0283 */
static const char str_status_blessed[] = "BLESSED ";       /* 028B */
static const char str_status_invis[] = "INVIS ";           /* 0294 */
static const char str_status_hasted[] = "HASTED ";         /* 029B */
static const char str_status_fshield[] = "F-SHIELD ";      /* 02A3 */
static const char str_status_mr_img[] = "MR IMG ";         /* 02AD */
static const char str_status_dead[] = "DEAD";              /* 02C0 */
static const char str_status_race_class_fmt[] = "%s %s";   /* 02E9 */
static const char str_status_ac_fmt[] = "AC: %d";          /* 02EF */
static const char str_status_hit_points[] = "HIT POINTS:"; /* 02F6 */
static const char str_status_slash[] = "/";                /* 0302 */
static const char str_status_move_left[] = "MOVE LEFT:";   /* 0304 */
static const char str_status_none[] = "NONE";              /* 030F */
static const char str_status_weapon[] = "WEAPON:";         /* 0314 */

// OTC DGROUP 00D1: g_combat_race_names, the seven pointers combat_status_draw copies to its stack:
// HUMAN (02C5), HALFLING (02CB), HALF ELF (02D4), GNOME (02DD), "ELF" (the original's HALF ELF +
// 5), DWARF (02E3) and "" (the original's "over map" + 8, its NUL).
static const char *const race_names[RACES] = {"HUMAN", "HALFLING", "HALF ELF", "GNOME",
                                              "ELF",   "DWARF",    ""};

// OTC DGROUP 15C4-1748: OVL12's strings (src/otc/OVL12.c). The plural "S" is the original's
// "SQUAD STATUS" + 11 and the empty suffix its "%d %s" + 5, its NUL.
static const char str_enemy_info_fmt[] = "%d %s";                                     /* 15C4 */
static const char str_enemy_undead[] = ", UNDEAD";                                    /* 15CA */
static const char str_enemy_evil[] = ", EVIL";                                        /* 15D3 */
static const char str_squad_ok[] = "^OK";                                             /* 15DA */
static const char str_squad_status[] = "SQUAD STATUS";                                /* 15DE */
static const char str_squad_ac[] = "AC:";                                             /* 15EB */
static const char str_squad_num_fmt[] = "%d";                                         /* 15EF */
static const char str_squad_hp[] = "HP:";                                             /* 15F2 */
static const char str_squad_slash[] = "/";                                            /* 15F6 */
static const char str_spell_not_effected_fmt[] = "%d %s%s %s NOT EFFECTED!";          /* 15F8 */
static const char str_spell_are[] = "ARE";                                            /* 1611 */
static const char str_spell_is[] = "IS";                                              /* 1615 */
static const char str_spell_squad_uneffected_fmt[] = "%d of SQUAD %s %s UNEFFECTED!"; /* 1618 */
static const char str_spell_uneffected_fmt[] = "%s IS UNEFFECTED.";                   /* 1636 */
static const char str_spell_killed_fmt[] = " %d %s%s %s KILLED!";                     /* 1648 */
static const char str_spell_squad_killed_fmt[] = " %d of %s'S SQUAD %s KILLED!";      /* 165C */
static const char str_spell_is_killed_fmt[] = " %s IS KILLED.";                       /* 1679 */
static const char str_spell_injured_fmt[] =
    " %d %s%s %s INJURED FOR A TOTAL OF %d DAMAGE."; /* 1688 */
static const char str_spell_squad_injured_fmt[] =
    " %d of %s'S SQUAD %s INJURED FOR A TOTAL OF %d DAMAGE.";                   /* 16B6 */
static const char str_spell_is_injured_fmt[] = " %s IS INJURED FOR %d.";        /* 16ED */
static const char str_spell_uninjured_group_fmt[] = "THE %sS ARE UNINJURED.";   /* 1704 */
static const char str_spell_uninjured_one_fmt[] = "THE %s IS UNIJURED.";        /* 171B */
static const char str_spell_squad_uninjured_fmt[] = "%s'S SQUAD IS UNINJURED."; /* 172F */
static const char str_spell_char_uninjured_fmt[] = "%s IS UNINJURED.";          /* 1748 */
static const char str_plural_s[] = "S";
static const char str_no_suffix[] = "";

// The original's strcpy: text with its NUL into buf.
static void panel_copy(char *buf, const char *text) { memcpy(buf, text, strlen(text) + 1); }

// The original's strcat: text with its NUL after buf's string.
static void panel_append(char *buf, const char *text) { panel_copy(buf + strlen(buf), text); }

// A 16-bit word read as signed, without an implementation-defined conversion (CODE_GUIDELINE
// §Data).
static int16_t panel_s16(uint16_t v)
{
    return v < 0x8000u ? (int16_t)v : (int16_t)((int32_t)v - 0x10000);
}

// A 32-bit word read as signed in the same way.
static int32_t panel_s32(uint32_t v)
{
    return v < 0x80000000u ? (int32_t)v : (int32_t)((int64_t)v - 0x100000000LL);
}

// The original's ((value x width) << 12) / divisor >> 12 in 32 bits (LXMUL@, LXLSH@, LDIV@,
// LXRSH@), as sheet_bar (char_sheet.c) computes it (D-6): the product and the shift wrap in 32
// bits; the quotient truncates toward zero and keeps its low 32 bits; the shift right is
// arithmetic, a floor division by 4096. The caller has tested the divisor for 0.
static int32_t panel_bar_value(int16_t value, int16_t width, int16_t divisor)
{
    uint32_t scaled = ((uint32_t)(int32_t)value * (uint32_t)(int32_t)width) << 12;
    int64_t quotient = (int64_t)panel_s32(scaled) / divisor;
    int32_t q = panel_s32((uint32_t)((uint64_t)quotient & 0xFFFFFFFFu));
    int64_t v = q >= 0 ? (int64_t)q / 4096 : -((-(int64_t)q + 4095) / 4096);
    return (int32_t)v;
}

// The bar's colour on the 32-bit value: green above 30, yellow above 15, else red.
static int16_t panel_bar_color(int32_t v)
{
    return (int16_t)(v > BAR_GREEN_ABOVE ? BAR_GREEN : v > BAR_YELLOW_ABOVE ? BAR_YELLOW : BAR_RED);
}

// The bar's fill: the value's low word.
static int16_t panel_bar_fill(int32_t v) { return panel_s16((uint16_t)((uint32_t)v & 0xFFFFu)); }

// TA-1.0.1.10 AD-12 (c) (D-7): c's name when it holds a NUL in its 26 bytes, else
// proc_fatal(FATAL_PORT, 0, fn) before a read past the field. Port-only, untraced.
static const char *panel_name(const CHARACTER *c, const char *fn)
{
    if (memchr(c->name, '\0', sizeof c->name) == NULL) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    return c->name;
}

// One draw from g_rand scaled to sides, as the original's rand() x sides / 8000h.
static int16_t panel_roll(int16_t sides)
{
    return (int16_t)((int32_t)brand_rand(&g_rand) * sides / 0x8000);
}

// The sound with the sound on (C12's mel_sound_play).
static void panel_sound(uint8_t sound)
{
    if (g_prefs.sound != 0) {
        mel_sound_play(sound, SOUND_VOLUME, SOUND_PAN);
    }
}

// [DR-1.0.1 #306] A dying cry (C-2): 17 for the undead (creature_bits 200h), else 11-16; one draw
// from g_rand on either path, before the sound test (TA-1.0.1.10 §4.5). Original: OTC
// combat_death_sound (CODE_04E2:00EA)
void combat_death_sound(CHARACTER *c)
{
    SJ_TRACE_FN();
    uint8_t sound = 0;
    if ((c->creature_bits & CREATURE_UNDEAD) == 0) {
        sound = (uint8_t)(panel_roll(6) + SOUND_DYING);
    } else {
        sound = (uint8_t)(panel_roll(1) + SOUND_UNDEAD);
    }
    panel_sound(sound);
}

// [DR-1.0.1 #306] One line of the message box under the map (C-2, D-2). NULL clears the box, line
// 0, msg_lines the colour (the lines before it scrolls). Else past msg_lines lines the box scrolls
// up by the font height + 1; the text at (11, 159 + line x (height + 1)); then the wait,
// combat_delay / 9 ticks of g_combat_ticks, redrawing the map, the figures (or the walker) and the
// status panel on every timer tick. msg_until keeps the original's 32-bit end; the test is
// TA-1.0.1.10 AD-11's (GD-1.0.1 PD-15): the 16-bit difference since the start against the length,
// so a message across the wrap ends after its length, and away from it at the original's tick. A
// negative delay gives one pass. No event (seam 7). Original: OTC combat_message_line
// (CODE_04E2:0543)
void combat_message_line(char *text, int16_t color)
{
    SJ_TRACE_FN();
    if (text == NULL) {
        gfx_fill_area(0, MSG_X1, MSG_Y1, MSG_X2, MSG_Y2);
        g_otc.msg_line = 0;
        g_otc.msg_lines = color;
        RECT r = {.x1 = MSG_X1, .y1 = MSG_Y1, .x2 = MSG_X2, .y2 = MSG_Y2};
        drawbuf_mark_dirty(&r);
        return;
    }
    int16_t height = g_font->height;
    if (g_otc.msg_line > g_otc.msg_lines) {
        g_otc.msg_line = g_otc.msg_lines;
        mouse_cursor_erase();
        gfx_scroll_area((int16_t)-(height + 1), MSG_X1, MSG_SCROLL_Y1, MSG_X2, MSG_Y2);
        RECT r = {.x1 = MSG_X1, .y1 = MSG_SCROLL_Y1, .x2 = MSG_X2, .y2 = MSG_Y2};
        drawbuf_mark_dirty(&r);
        mouse_cursor_draw();
    }
    int16_t y = (int16_t)(g_otc.msg_line * height + g_otc.msg_line + MSG_SCROLL_Y1);
    text_move_to(MSG_TEXT_X, y);
    gfx_set_color(color);
    text_draw(text);
    RECT line = {.x1 = MSG_TEXT_X, .y1 = y, .x2 = MSG_X2, .y2 = (int16_t)(y + height)};
    drawbuf_mark_dirty(&line);
    uint16_t start = g_otc.ticks;
    int32_t length = (int32_t)g_prefs.combat_delay / MSG_DELAY_DIVISOR;
    g_otc.msg_until = (int32_t)start + length;
    do {
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        mouse_cursor_erase();
        map_draw_tiles(g_otc.map, g_otc.tile_lib, g_otc.view_cell);
        map_draw_dressings(g_otc.map, g_otc.dress_lib, g_otc.view_cell);
        map_draw_danims(g_otc.map, g_otc.tnm_lib, g_otc.view_cell);
        if (g_otc.phase < PHASE_WALK) {
            figures_draw(g_otc.icon_lib, g_otc.view_cell);
            figure_draw_active_frame();
        } else {
            walker_draw(g_otc.icon_lib, g_otc.view_cell);
        }
        combat_status_draw();
        mouse_cursor_draw();
        drawbuf_mark_dirty(&g_otc.view_rect);
        drawbuf_present();
    } while ((int32_t)(uint16_t)(g_otc.ticks - start) < length);
    g_otc.msg_line++;
}

// [DR-1.0.1 #306] A message, split once when it is wider than 300 pixels (C-2, D-3): the longest
// head that fits, then back from the first character past it to a space, which becomes a NUL in
// the caller's text (kept: GD-1.0.1 RL-1); the head, then the rest, not split again. The search
// past the text's start is proc_fatal(FATAL_PORT, 0, "combat_message") before the step
// (TA-1.0.1.10 AD-12 (c); no message the game forms reaches it: CP_306 C-4). NULL clears the box,
// color the line count. Original: OTC combat_message (CODE_04E2:073F)
void combat_message(char *text, int16_t color)
{
    SJ_TRACE_FN();
    if (text == NULL) {
        combat_message_line(NULL, color);
        return;
    }
    if (text_width(text) <= MSG_WIDTH) {
        combat_message_line(text, color);
        return;
    }
    char *p = text + strlen(text) - 1;
    char saved = *p;
    *p = '\0';
    while (text_width(text) > MSG_WIDTH) {
        *p = saved;
        p--;
        saved = *p;
        *p = '\0';
    }
    *p = saved;
    while (*p != ' ') {
        if (p == text) {
            proc_fatal(FATAL_PORT, 0, "combat_message");
        }
        p--;
    }
    *p = '\0';
    p++;
    combat_message_line(text, color);
    combat_message_line(p, color);
}

// [DR-1.0.1 #306] OTC's panel (TA-1.0.1.10 AD-6; C-2, D-4): the erase stack restored, opoh.msh at
// (182, 0) with the erase buffer off (error_exit 242h, after C2's FATAL_FILE for a manifest name:
// CP_306 C-4), freed; flag 1 on each of buttons and the chain drawn. Static: SF3's
// combat_panel_draw (game/space) keeps the name; the other otc_*.c files call
// deck_combat_panel_draw. Original: OTC combat_panel_draw (CODE_04E2:0B77)
static void combat_panel_draw(GADGET *buttons)
{
    SJ_TRACE_FN();
    drawbuf_erase_restore();
    mouse_hide();
    uint8_t *img = msh_load(str_panel_opoh);
    if (img == NULL) {
        error_exit(ERROR_PANEL_OPOH);
    }
    g_drawbuf_erase_enabled = 0;
    msh_draw(img, PANEL_X, 0);
    mem_free_wrapper(img, str_panel_opoh);
    if (buttons != NULL) {
        for (GADGET *g = buttons; g != NULL; g = g->next) {
            g->flags = (uint16_t)(g->flags | 1);
        }
        gui_draw_controls(buttons);
    }
    mouse_show();
    drawbuf_present();
}

// [DR-1.0.1 #306] Port-only (TA-1.0.1.10 AD-6; D-4): the forwarder the other otc_*.c files call.
// No trace, no original.
void deck_combat_panel_draw(GADGET *buttons) { combat_panel_draw(buttons); }

// The door's UNLOCK (C-2, D-5): phase 5; chance 15, or 5 x DEX - 65 above DEX 16; + 5 without
// ac_bonus, else - 20; at least 10; one draw: below it the lock is picked (1), else phase 3 (0).
static int16_t door_unlock(int16_t cell)
{
    const CHARACTER *a = g_otc.active;
    g_otc.phase = PHASE_LOCK_PICKED;
    int16_t chance = DOOR_CHANCE;
    if (a->abilities[5] > DOOR_DEX_BASE) {
        chance = (int16_t)(a->abilities[5] * 5 - 65);
    }
    if (a->ac_bonus == 0) {
        chance = (int16_t)(chance + 5);
    } else {
        chance = (int16_t)(chance - 20);
    }
    if (chance < DOOR_CHANCE_FLOOR) {
        chance = DOOR_CHANCE_FLOOR;
    }
    if (panel_roll(100) < chance) {
        panel_sound(SOUND_LOCK_PICKED);
        OML_CELL *c = deck_oml_cell(g_otc.map, cell, "door_locked_dialog");
        c->flags = (uint8_t)(c->flags & ~CELL_LOCKED);
        combat_message((char *)str_door_picked, COLOR_MESSAGE);
        return 1;
    }
    g_otc.phase = PHASE_DOOR_FAILED;
    combat_message((char *)str_door_pick_failed, COLOR_MESSAGE);
    return 0;
}

// The door's SMASH (C-2, D-5): one draw of 20 above STR bounces (phase 3, 0); else the door
// opens (1, the phase kept).
static int16_t door_smash(int16_t cell)
{
    if (panel_roll(20) > (int16_t)g_otc.active->abilities[0]) {
        panel_sound(SOUND_BOUNCE);
        combat_message((char *)str_door_bounce, COLOR_MESSAGE);
        g_otc.phase = PHASE_DOOR_FAILED;
        return 0;
    }
    panel_sound(SOUND_SMASHED);
    OML_CELL *c = deck_oml_cell(g_otc.map, cell, "door_locked_dialog");
    c->flags = (uint8_t)(c->flags & ~CELL_LOCKED);
    combat_message((char *)str_door_smashed, COLOR_MESSAGE);
    return 1;
}

// [DR-1.0.1 #306] The locked door's box (C-2, D-5): 0 at once for a computer-controlled
// combatant; else "DOOR IS LOCKED!" over a saved layer with ^UNLOCK (only for class_bits 40h),
// ^SMASH and ^LEAVE; ESC or a right click leave with 0 at once (no cursor draw or present that
// pass). The cell's write goes through deck_oml_cell (TA-1.0.1.10 §4.4), cell sign-extended.
// Original: OTC door_locked_dialog (CODE_04E2:0C31)
int16_t door_locked_dialog(int16_t cell)
{
    SJ_TRACE_FN();
    if (g_otc.active->ai != 0) {
        return 0;
    }
    mouse_hide();
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, "%s", str_door_is_locked);
    int16_t cx = (int16_t)(g_gfx_target_max_x >> 1);
    int16_t cy = (int16_t)(g_gfx_target_max_y >> 1);
    RECT r = {.x1 = (int16_t)(cx - 55),
              .y1 = (int16_t)(cy - 22),
              .x2 = (int16_t)(cx + 56),
              .y2 = (int16_t)(cy + 23)};
    GFX_LAYER *layer = gfx_layer_save(r.x1, r.y1, r.x2, r.y2, NULL);
    GADGET panel;
    memset(&panel, 0, sizeof panel);
    panel.x = (int16_t)(r.x1 + 2);
    panel.y = (int16_t)(r.y1 + 2);
    panel.w = (int16_t)(r.x2 - r.x1 - 4);
    panel.h = (int16_t)(r.y2 - r.y1 - 4);
    panel.flags = PANEL_STYLE_FLAGS;
    gui_draw_panel(&panel, 0);
    int16_t by = (int16_t)(r.y1 + 23);
    GADGET *buttons = gui_button_create(BTN_UNLOCK, BUTTON_GROUP, (int16_t)(r.x1 + 6), by, BUTTON_W,
                                        BUTTON_H, 'U', str_door_unlock);
    buttons->flags = (uint16_t)(buttons->flags & ~BUTTON_NOT_DEFAULT);
    buttons->next = gui_button_create(BTN_SMASH, BUTTON_GROUP, (int16_t)(r.x1 + 40), by, BUTTON_W,
                                      BUTTON_H, 'S', str_door_smash);
    buttons->next->flags = (uint16_t)(buttons->next->flags & ~BUTTON_NOT_DEFAULT);
    buttons->next->next = gui_button_create(BTN_LEAVE, BUTTON_GROUP, (int16_t)(r.x1 + 74), by,
                                            BUTTON_W, BUTTON_H, 'L', str_door_leave);
    buttons->next->next->flags = (uint16_t)(buttons->next->next->flags & ~BUTTON_NOT_DEFAULT);
    int16_t tx = (int16_t)(r.x1 + 20);
    int16_t ty = (int16_t)(r.y1 + 10);
    gfx_set_color(g_gui_color_dark);
    text_move_to(tx, ty);
    text_draw(g_sprintf_buf);
    gfx_set_color(COLOR_BOX_TEXT);
    text_move_to((int16_t)(tx - 1), (int16_t)(ty - 1));
    text_draw(g_sprintf_buf);
    gui_draw_controls(buttons);
    if (g_otc.active->class_bits != CLASS_THIEF) {
        gui_button_disable(buttons, BTN_UNLOCK);
    }
    drawbuf_mark_dirty(&r);
    drawbuf_present();
    mouse_show();
    gui_dispatch(buttons, NULL, NULL, -1);
    input_flush();
    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    GUI_RESULT res;
    memset(&res, 0, sizeof res);
    int16_t done = 0;
    int16_t result = 0;
    while (done == 0) {
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        mouse_cursor_erase();
        int16_t code = 0;
        if (input_get(&ev) != 0) {
            code = ev.code;
            if (ev.code == KEY_ESC || ev.type == EV_RIGHT_RELEASE) {
                result = 0;
                break;
            }
        }
        if ((code != 0 || g_gui_state != 0) && gui_dispatch(buttons, &res, &ev, buttons->id) != 0) {
            if (res.id == BTN_UNLOCK) {
                done = 1;
                result = door_unlock(cell);
            } else if (res.id == BTN_SMASH) {
                done = 1;
                result = door_smash(cell);
            } else if (res.id == BTN_LEAVE) {
                done = 1;
            }
        }
        mouse_cursor_draw();
        drawbuf_present();
    }
    mouse_hide();
    gui_controls_free(buttons);
    gfx_layer_restore(layer);
    gfx_layer_free(layer);
    drawbuf_mark_dirty(&r);
    mouse_show();
    drawbuf_present();
    input_flush();
    gui_dispatch(g_otc.panel, NULL, NULL, -1);
    return result;
}

// [DR-1.0.1 #306] The status panel's condition line into buf (C-2, D-6): hp -10 or below "DEAD"
// (the original's "NEAR DEATH" test inside it is dead code, not ported); else the words of c's
// conditions, then, when not empty, cut from its last character while wider than 90 pixels, the
// first cut taking two characters (kept: GD-1.0.1 RL-1). Returns buf. Original: OTC
// char_status_text (CODE_04E2:51CB)
char *char_status_text(CHARACTER *c, char *buf)
{
    SJ_TRACE_FN();
    *buf = '\0';
    if (c->hp <= STATUS_DEAD) {
        panel_copy(buf, str_status_dead);
        return buf;
    }
    if (char_has_condition(c, COND_POISONED) != 0) {
        panel_append(buf, str_status_pois);
    }
    if (char_has_condition(c, COND_ILL) != 0) {
        panel_append(buf, str_status_ill);
    }
    if (char_has_condition(c, COND_HELD) != 0) {
        panel_append(buf, str_status_held);
    }
    if (char_has_condition(c, COND_SLEEP) != 0) {
        panel_append(buf, str_status_slept);
    }
    if (char_has_condition(c, COND_SLOW) != 0) {
        panel_append(buf, str_status_slowed);
    }
    if (char_has_condition(c, COND_BLESS) != 0 || char_has_condition(c, COND_BLESS_2) != 0) {
        panel_append(buf, str_status_blessed);
    }
    if (char_has_condition(c, COND_INVISIBLE) != 0) {
        panel_append(buf, str_status_invis);
    }
    if (char_has_condition(c, COND_HASTE) != 0) {
        panel_append(buf, str_status_hasted);
    }
    if (char_has_condition(c, COND_FIRE_SHIELD) != 0 ||
        char_has_condition(c, COND_FIRE_SHIELD_2) != 0) {
        panel_append(buf, str_status_fshield);
    }
    if (char_has_condition(c, COND_MIRROR_IMAGE) != 0) {
        panel_append(buf, str_status_mr_img);
    }
    if (*buf != '\0') {
        char *p = buf + strlen(buf) - 1;
        while (text_width(buf) > STATUS_WIDTH) {
            p--;
            *p = '\0';
        }
    }
    return buf;
}

// The hit-point bar of a combatant at (x, y), width pixels wide; hp_max 0, where LDIV@ raised
// "Divide error", is proc_fatal(FATAL_PORT, 0, fn) (TA-1.0.1.10 AD-12 (b); CP_306 C-4).
static void panel_hp_bar(int16_t x, int16_t y, int16_t width, const CHARACTER *c, const char *fn)
{
    if (c->hp_max == 0) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    int32_t v = panel_bar_value(c->hp, width, c->hp_max);
    gui_draw_bar(x, y, panel_bar_color(v), width, panel_bar_fill(v));
}

// [DR-1.0.1 #306] The status panel right of the map for the active combatant (C-2, D-6): bwood at
// (184, 106), the name; ours only race and class, AC; hit points as numbers for ours without
// hp_bars, else a 70-pixel bar; moves left, "NONE" at 0, numbers or a bar; the weapon; the
// condition line, formatted into g_sprintf_buf as the original (CP_306 C-3). The GUI colours B0h,
// B7h, BFh, restored to 30h, 34h, 3Dh. A race past the seven names (side 0) and a name with no
// NUL are proc_fatal(FATAL_PORT, 0, "combat_status_draw") first (AD-12 (c)). Original: OTC
// combat_status_draw (CODE_04E2:5412)
void combat_status_draw(void)
{
    SJ_TRACE_FN();
    const FIGURE *fig = &g_otc.figures[g_otc.init_order[g_otc.order_pos].figure];
    CHARACTER *a = g_otc.active;
    if (fig->side == 0 && a->race >= RACES) {
        proc_fatal(FATAL_PORT, 0, "combat_status_draw");
    }
    const char *name = panel_name(a, "combat_status_draw");
    gui_set_colors(0xB0, 0xB7, 0xBF);
    msh_draw(g_otc.bwood, 184, 106);
    text_draw_shadowed(STATUS_X, 109, 0x0B, name);
    if (fig->side == 0) {
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_status_race_class_fmt,
                 race_names[a->race], class_name(a->class_bits));
        text_draw_shadowed(STATUS_X, 116, 0x0F, g_sprintf_buf);
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_status_ac_fmt, 10 - (int)a->ac_bonus);
        text_draw_shadowed(STATUS_X + 85, 116, 0x0F, g_sprintf_buf);
    }
    text_draw_shadowed(STATUS_X, 123, 0x0F, str_status_hit_points);
    if (g_prefs.hp_bars == 0 && fig->side == 0) {
        text_draw_shadowed(STATUS_X + 63, 123, 0x0F, str_status_slash);
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_combat_d_fmt, (int)a->hp);
        text_draw_shadowed(STATUS_X + 50, 123, 0x0F, g_sprintf_buf);
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_combat_d_fmt, (int)a->hp_max);
        text_draw_shadowed(STATUS_X + 72, 123, 0x0F, g_sprintf_buf);
    } else {
        panel_hp_bar(STATUS_X + 55, 123, STATUS_BAR_W, a, "combat_status_draw");
    }
    text_draw_shadowed(STATUS_X, 130, 0x0F, str_status_move_left);
    if (g_otc.moves == 0) {
        text_draw_shadowed(STATUS_X + 55, 130, 0x0F, str_status_none);
    } else if (g_prefs.hp_bars == 0 && fig->side == 0) {
        text_draw_shadowed(STATUS_X + 59, 130, 0x0F, str_status_slash);
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_combat_d_fmt, (int)g_otc.moves);
        text_draw_shadowed(STATUS_X + 46, 130, 0x0F, g_sprintf_buf);
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_combat_d_fmt, (int)a->move);
        text_draw_shadowed(STATUS_X + 68, 130, 0x0F, g_sprintf_buf);
    } else {
        int32_t v = a->move != 0 ? panel_bar_value(g_otc.moves, STATUS_BAR_W, a->move) : 0;
        gui_draw_bar(STATUS_X + 55, 130, BAR_GREEN, STATUS_BAR_W, panel_bar_fill(v));
    }
    text_draw_shadowed(STATUS_X, 137, 0x0F, str_status_weapon);
    text_draw_shadowed(STATUS_X + 38, 137, 0x11, g_otc.weapon_name);
    (void)char_status_text(a, g_sprintf_buf);
    if (g_sprintf_buf[0] != '\0') {
        text_draw_shadowed(STATUS_X, 144, 0x0A, g_sprintf_buf);
    }
    gui_set_colors(0x30, 0x34, 0x3D);
}

// [DR-1.0.1 #306] The main panel for a new active combatant (C-2, D-8): undo disabled; spells for
// a cleric or a mage; turn undead for a cleric, or a paladin above level 2; attack enabled unless
// a missile weapon meets an adjacent enemy (combat_enemy_adjacent asked only then); delay and
// guard enabled, can_delay 1; the buttons' animations started. Original: OTC
// combat_buttons_update (CODE_04E2:57AE)
void combat_buttons_update(void)
{
    SJ_TRACE_FN();
    GADGET *b = g_otc.main_buttons;
    const CHARACTER *a = g_otc.active;
    gui_button_disable(b, BTN_UNDO);
    if (a->class_bits == CLASS_CLERIC || a->class_bits == CLASS_MAGE) {
        gui_button_enable(b, BTN_SPELLS);
    } else {
        gui_button_disable(b, BTN_SPELLS);
    }
    if (a->class_bits == CLASS_CLERIC || (a->class_bits == CLASS_PALADIN && a->level > 2)) {
        gui_button_enable(b, BTN_TURN_UNDEAD);
    } else {
        gui_button_disable(b, BTN_TURN_UNDEAD);
    }
    if (g_otc.weapon_missile != 0 && combat_enemy_adjacent(&g_otc) != 0) {
        gui_button_disable(b, BTN_ATTACK);
        g_otc.can_attack = 0;
    } else {
        gui_button_enable(b, BTN_ATTACK);
        g_otc.can_attack = 1;
    }
    gui_button_enable(b, BTN_DELAY);
    gui_button_enable(b, BTN_GUARD);
    g_otc.can_delay = 1;
    mouse_hide();
    gui_start_anims(b);
    mouse_show();
}

// [DR-1.0.1 #306] A click inside the view, x 8-175 and y 7-150 (any event type), on another cell
// than the active figure's becomes the direction key towards it: type 6, the code by the signs of
// dx and dy (C-2, D-8). The row is (y - 8) / 24 with C's truncation as the original's idiv, so y
// 7 gives the view's first row. A rule function on s (TA-1.0.1.10 §4.11, AD-4); a map of width 0,
// LDIV's divide error, is proc_fatal(FATAL_PORT, 0, "combat_click_to_key") before the division
// (AD-12 (b)). Original: OTC combat_click_to_key (CODE_04E2:5A29)
void combat_click_to_key(const OtcState *s, INPUT_EVENT *ev)
{
    SJ_TRACE_FN();
    if (ev->x <= VIEW_X1 || ev->x >= VIEW_X2 || ev->y <= VIEW_Y1 || ev->y >= VIEW_Y2) {
        return;
    }
    int16_t w = (int16_t)s->map->h.width;
    if (w == 0) {
        proc_fatal(FATAL_PORT, 0, "combat_click_to_key");
    }
    int16_t col = (int16_t)((ev->x - VIEW_ORIGIN) / CELL_PX + s->view_cell % w);
    int16_t row = (int16_t)((ev->y - VIEW_ORIGIN) / CELL_PX + s->view_cell / w);
    int16_t ax = s->active_pos->x;
    int16_t ay = s->active_pos->y;
    int16_t dx = (int16_t)(col - ax);
    int16_t dy = (int16_t)(row - ay);
    if (col == ax && row == ay) {
        return;
    }
    ev->type = EV_KEY;
    if (row == ay) {
        ev->code = dx < 1 ? KEY_LEFT : KEY_RIGHT;
    } else if (col == ax) {
        ev->code = dy < 1 ? KEY_UP : KEY_DOWN;
    } else if (dx > 0 && dy > 0) {
        ev->code = KEY_PGDN;
    } else if (dx < 0 && dy > 0) {
        ev->code = KEY_END;
    } else if (dx < 0 && dy < 0) {
        ev->code = KEY_HOME;
    } else {
        ev->code = KEY_PGUP;
    }
}

// [DR-1.0.1 #306] VIEW on an enemy figure (C-2, D-9): "<alive> <name>" in a message box (B0h),
// ", UNDEAD" when the active combatant has condition 15h and c is undead, else ", EVIL" when it
// has 12h or is a paladin and c's alignment has 20h. A name with no NUL is
// proc_fatal(FATAL_PORT, 0, "enemy_figure_info") (AD-12 (c)). Original: OTC enemy_figure_info
// (OVL12:004A)
void enemy_figure_info(CHARACTER *c, FIGURE *fig)
{
    SJ_TRACE_FN();
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_enemy_info_fmt, (int)fig->alive,
             panel_name(c, "enemy_figure_info"));
    const CHARACTER *a = g_otc.active;
    if (char_has_condition(a, COND_DETECT_UNDEAD) == 0) {
        if ((char_has_condition(a, COND_DETECT_EVIL) != 0 || a->class_bits == CLASS_PALADIN) &&
            (c->alignment & ALIGN_EVIL) != 0) {
            panel_append(g_sprintf_buf, str_enemy_evil);
        }
    } else if ((c->creature_bits & CREATURE_UNDEAD) != 0) {
        panel_append(g_sprintf_buf, str_enemy_undead);
    }
    gui_message_box(g_sprintf_buf, COLOR_BOX_TEXT, 0, 0);
}

// [DR-1.0.1 #306] VIEW on one of our groups (C-2, D-9): the "SQUAD STATUS" box at (max_x / 2 +
// 24, max_y / 2 - 99), 136 x 120, with ^OK; per member its BOARD.CRW record (fig->first + i, the
// seek in 32 bits) through one record buffer zeroed at the start and C4's codec, so a short read
// keeps the last record's bytes (CP_302 D-8's rule); its name, AC and hit points as numbers or a
// 60-pixel bar. ^OK, ESC or a right click close it; no layer, so the box stays drawn
// (TA-1.0.1.10 AD-13). A member's name with no NUL or, in a bar, hp_max 0 is
// proc_fatal(FATAL_PORT, 0, "squad_status_screen") (AD-12). Original: OTC squad_status_screen
// (OVL12:00F5)
void squad_status_screen(FIGURE *fig)
{
    SJ_TRACE_FN();
    static const char fn[] = "squad_status_screen";
    uint8_t rec[CHARACTER_SIZE];
    memset(rec, 0, sizeof rec);
    CHARACTER c;
    mouse_hide();
    FILEOBJ *board = g_otc.board_file;
    file_seek(board, (int32_t)fig->first * CHARACTER_SIZE, 0);
    enum { BOX_W = 0x88, BOX_H = 0x78 };
    RECT r;
    r.x1 = (int16_t)((g_gfx_target_max_x >> 1) - (BOX_W >> 1) + 0x5C);
    r.y1 = (int16_t)((g_gfx_target_max_y >> 1) - (BOX_H >> 1) - 0x27);
    r.x2 = (int16_t)(r.x1 + BOX_W);
    r.y2 = (int16_t)(r.y1 + BOX_H);
    GADGET panel;
    memset(&panel, 0, sizeof panel);
    panel.x = (int16_t)(r.x1 + 2);
    panel.y = (int16_t)(r.y1 + 2);
    panel.w = (int16_t)(r.x2 - r.x1 - 4);
    panel.h = (int16_t)(r.y2 - r.y1 - 4);
    panel.flags = PANEL_STYLE_FLAGS;
    gui_draw_panel(&panel, 0);
    GADGET *btn =
        gui_button_create(BTN_OK, BUTTON_GROUP, (int16_t)(r.x1 + (BOX_W >> 1) - 15),
                          (int16_t)(r.y1 + BOX_H - 21), BUTTON_W, BUTTON_H, 'O', str_squad_ok);
    btn->flags = (uint16_t)(btn->flags & ~BUTTON_NOT_DEFAULT);
    gui_draw_title(BOX_W - 4, (int16_t)(r.x1 - 1), (int16_t)(r.y1 + 4), str_squad_status);
    int16_t x = r.x1;
    int16_t y0 = (int16_t)(r.y1 + 10);
    int16_t dy = 4;
    for (int16_t i = 0; i < (int16_t)fig->members; i++) {
        (void)file_read(board, rec, CHARACTER_SIZE);
        world_character_read(rec, &c);
        text_draw_shadowed((int16_t)(x + 5), (int16_t)(y0 + dy), 0x0B, panel_name(&c, fn));
        dy = (int16_t)(dy + 8);
        int16_t y = (int16_t)(y0 + dy);
        text_draw_shadowed((int16_t)(x + 10), y, COLOR_BOX_TEXT, str_squad_ac);
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_squad_num_fmt, 10 - (int)c.ac_bonus);
        text_draw_shadowed((int16_t)(x + 30), y, 0x0F, g_sprintf_buf);
        text_draw_shadowed((int16_t)(x + 55), y, COLOR_BOX_TEXT, str_squad_hp);
        if (g_prefs.hp_bars == 0) {
            text_draw_shadowed((int16_t)(x + 87), y, COLOR_BOX_TEXT, str_squad_slash);
            snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_squad_num_fmt, (int)c.hp);
            text_draw_shadowed((int16_t)(x + 71), y, 0x0F, g_sprintf_buf);
            snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_squad_num_fmt, (int)c.hp_max);
            text_draw_shadowed((int16_t)(x + 99), y, 0x0F, g_sprintf_buf);
        } else {
            panel_hp_bar((int16_t)(x + 71), y, SQUAD_BAR_W, &c, fn);
        }
        dy = (int16_t)(dy + 8);
    }
    gui_draw_controls(btn);
    drawbuf_mark_dirty(&r);
    drawbuf_present();
    mouse_show();
    gui_dispatch(btn, NULL, NULL, -1);
    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    GUI_RESULT res;
    memset(&res, 0, sizeof res);
    int16_t done = 0;
    while (done == 0) {
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        mouse_cursor_erase();
        int16_t code = 0;
        if (input_get(&ev) != 0) {
            code = ev.code;
            if (ev.code == KEY_ESC || ev.type == EV_RIGHT_RELEASE) {
                break;
            }
        }
        if ((code != 0 || g_gui_state != 0) && gui_dispatch(btn, &res, &ev, btn->id) != 0) {
            done = 1;
        }
        mouse_cursor_draw();
        drawbuf_present();
    }
    mouse_hide();
    gui_controls_free(btn);
    drawbuf_mark_dirty(&r);
    mouse_show();
    drawbuf_present();
}

// IS for one, ARE for more (the counts' signed test against 2).
static const char *panel_verb(int16_t count) { return count < 2 ? str_spell_is : str_spell_are; }

// The plural suffix for more than one.
static const char *panel_plural(int16_t count) { return count < 2 ? str_no_suffix : str_plural_s; }

// [DR-1.0.1 #306] The messages of a damage spell on a figure (C-2, D-9): the resisted members
// (0Fh); with no damage and none resisted, uninjured ("THE %s IS UNIJURED.", sic, kept: GD-1.0.1
// RL-1); with damage, the killed (E0h, after the death sound) and the injured (0Eh) with the total
// damage, which the disassembly passes to all three injured forms (CP_306 C-3). c names the
// member, fig gives the side and the members. A name with no NUL is proc_fatal(FATAL_PORT, 0,
// "spell_result_report") (AD-12 (c)). Original: OTC spell_result_report (OVL12:04CC)
void spell_result_report(int16_t killed, int16_t injured, int16_t resisted, int16_t damage,
                         CHARACTER *c, FIGURE *fig)
{
    SJ_TRACE_FN();
    static const char fn[] = "spell_result_report";
    if (resisted != 0) {
        const char *name = panel_name(c, fn);
        if (fig->side == 0) {
            if (resisted < 2) {
                snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_spell_uneffected_fmt, name);
            } else {
                snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_spell_squad_uneffected_fmt,
                         (int)resisted, name, str_spell_are);
            }
        } else {
            snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_spell_not_effected_fmt, (int)resisted,
                     name, panel_plural(resisted), panel_verb(resisted));
        }
        combat_message(g_sprintf_buf, COLOR_MESSAGE);
    }
    if (damage == 0) {
        if (resisted != 0) {
            return;
        }
        const char *name = panel_name(c, fn);
        if (fig->side == 0) {
            snprintf(g_sprintf_buf, sizeof g_sprintf_buf,
                     fig->members == 0 ? str_spell_char_uninjured_fmt
                                       : str_spell_squad_uninjured_fmt,
                     name);
        } else {
            snprintf(g_sprintf_buf, sizeof g_sprintf_buf,
                     fig->members == 0 ? str_spell_uninjured_one_fmt
                                       : str_spell_uninjured_group_fmt,
                     name);
        }
        combat_message(g_sprintf_buf, COLOR_MESSAGE);
        return;
    }
    if (killed != 0) {
        const char *name = panel_name(c, fn);
        if (fig->side == 0) {
            if (fig->members < 2) {
                snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_spell_is_killed_fmt, name);
            } else {
                snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_spell_squad_killed_fmt,
                         (int)killed, name, panel_verb(killed));
            }
        } else {
            snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_spell_killed_fmt, (int)killed, name,
                     panel_plural(killed), panel_verb(killed));
        }
        combat_death_sound(c);
        combat_message(g_sprintf_buf, COLOR_KILLED);
    }
    if (injured != 0) {
        const char *name = panel_name(c, fn);
        if (fig->side == 0) {
            if (fig->members < 2) {
                snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_spell_is_injured_fmt, name,
                         (int)damage);
            } else {
                snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_spell_squad_injured_fmt,
                         (int)injured, name, panel_verb(injured), (int)damage);
            }
        } else {
            snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_spell_injured_fmt, (int)injured, name,
                     panel_plural(injured), panel_verb(injured), (int)damage);
        }
        combat_message(g_sprintf_buf, COLOR_INJURED);
    }
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
