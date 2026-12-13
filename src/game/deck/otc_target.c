// [DR-1.0.1 #312] game/deck's targeting (TA-1.0.1.10 §4.1, §4.2, §4.7, §4.11, AD-4, AD-12, AD-13;
// GD-1.0.1 RL-1, RL-2, RL-4, PD-64, §13; coding plan CP_312 D-1, D-3, D-5 to D-8): OVL14's fifteen,
// the click's cell, the facing, the figure at a cell, the line of sight, the target's panel, the
// eight cursor steps, combat_target_select and attack_result_report (SJ_decomp src/otc/OVL14.c;
// docs/game/otc-attacks.md "Choosing a target", "The line of sight", "The target's panel", "The
// attack's outcome", "Quirks (P5.63)"), as the original in its order, with the tables and strings
// they read. [DR-1.0.1 #319] combat_line_of_sight reads no cell outside the level (TA-1.0.1.10
// AD-12's #331 line; coding plan CP_319 D-9).
#include "game/deck/deck.h"
#include "deck_internal.h"

#include "audio/audio.h"
#include "engine/draw/draw.h"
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

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

// snprintf, memset, memcpy and memchr are bounded here; the analyzer asks for Annex K's _s forms,
// which are not portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// The original's constants (CP_312 C-2, C-3, D-1): the view's pixel bounds and cell size, the
// cell's flags, the modes, the buttons and keys, the colours, the target panel's places, the bar,
// the sounds and the projectile kinds, the members' hit points.
enum {
    VIEW_X1 = 7,
    VIEW_X2 = 0xB0,
    VIEW_Y1 = 6,
    VIEW_Y2 = 0x97,
    VIEW_ORIGIN = 8,
    CELL_PX = 24,
    CELL_HALF = 12,
    CELL_BLOCKS = 0x01,
    CELL_DOOR = 0x02,
    CELL_VISIBLE = 0x04,
    CELL_STAIRS = 0x08,
    CELL_LOCKED = 0x10,
    CELL_OPEN = 0x20,
    MODE_ANY = 0,
    MODE_OWN_SIDE = 3,
    MODE_NO_SEARCH = 4,
    MODE_ANY_NO_SEARCH = 1,
    FACING_UP = 0,
    FACING_DOWN = 1,
    FACING_LEFT = 2,
    FACING_RIGHT = 3,
    VIEW_ROW_TOP = 2,
    VIEW_ROW_BOTTOM = 4,
    VIEW_COL_LEFT = 2,
    VIEW_COL_RIGHT = 5,
    BTN_FIRST = 0x14,
    BTN_SPAN = 10,
    BTN_NW = 0,
    BTN_N = 1,
    BTN_NE = 2,
    BTN_W = 3,
    BTN_SELECT = 4,
    BTN_E = 5,
    BTN_SW = 6,
    BTN_S = 7,
    BTN_SE = 8,
    BTN_EXIT = 9,
    EV_PRESS = 3,
    EV_KEY = 6,
    KEY_ENTER = 0x0D,
    KEY_ESC = 0x1B,
    KEY_1 = 0x31,
    KEY_3 = 0x33,
    KEY_7 = 0x37,
    KEY_9 = 0x39,
    KEY_HOME = -0x47,
    KEY_UP = -0x48,
    KEY_PGUP = -0x49,
    KEY_LEFT = -0x4B,
    KEY_RIGHT = -0x4D,
    KEY_END = -0x4F,
    KEY_DOWN = -0x50,
    KEY_PGDN = -0x51,
    GUI_LIGHT = 0xB0,
    GUI_FACE = 0xB7,
    GUI_DARK = 0xBF,
    GUI_LIGHT_OTC = 0x30,
    GUI_FACE_OTC = 0x34,
    GUI_DARK_OTC = 0x3D,
    COLOR_BOX = 0xB0,
    COLOR_MARK = 0xF0,
    COLOR_NAME = 0x0B,
    COLOR_TEXT = 0x0F,
    COLOR_WEAPON = 0x11,
    COLOR_STATUS = 0x0A,
    COLOR_MESSAGE = 0x0F,
    COLOR_INJURED = 0x0E,
    COLOR_KILLED = 0xE0,
    PANEL_BWOOD_X = 184,
    PANEL_BWOOD_Y = 106,
    PANEL_X = 0xBC,
    PANEL_NAME_Y = 0x6D,
    PANEL_RACE_Y = 0x74,
    PANEL_AC_X = 0x111,
    PANEL_HP_Y = 0x7B,
    PANEL_HP_SLASH_X = 0xFB,
    PANEL_HP_X = 0xEE,
    PANEL_HP_MAX_X = 0x104,
    PANEL_BAR_X = 0xF3,
    PANEL_MOVE_Y = 0x82,
    PANEL_MOVE_SLASH_X = 0xF7,
    PANEL_MOVE_X = 0xEA,
    PANEL_MOVE_MAX_X = 0x100,
    PANEL_WEAPON_Y = 0x89,
    PANEL_WEAPON_X = 0xE2,
    PANEL_STATUS_Y = 0x90,
    AC_BASE = 10,
    RACES = 7,
    BAR_W = 0x46,
    BAR_GREEN = 2,
    BAR_YELLOW = 0x0E,
    BAR_RED = 4,
    BAR_GREEN_ABOVE = 30,
    BAR_YELLOW_ABOVE = 15,
    SOUND_VOLUME = 6000,
    SOUND_PAN = 6001,
    SOUND_MISSILE = 0x1C,
    SOUND_MISS = 0x1D,
    SOUND_HIT = 0x1E,
    HIT_SOUNDS = 4,
    PROJECTILE_MISS = 0x0D,
    PROJECTILE_HIT = 0,
    USE_MISSILE = 0x01,
    VERB_MIN = 3,
    HP_DEAD = -10
};

// OTC DGROUP 17B2-1801: the target panel's strings (src/otc/OVL14.c).
static const char str_target_race_human[] = "HUMAN";       /* 17B2 */
static const char str_target_race_halfling[] = "HALFLING"; /* 17B8 */
static const char str_target_race_half_elf[] = "HALF ELF"; /* 17C1 */
static const char str_target_race_gnome[] = "GNOME";       /* 17CA */
static const char str_target_race_dwarf[] = "DWARF";       /* 17D0 */
static const char str_target_race_class_fmt[] = "%s %s";   /* 17D6 */
static const char str_target_ac_fmt[] = "AC: %d";          /* 17DC; + 4: "%d" */
static const char str_target_hit_points[] = "HIT POINTS:"; /* 17E3 */
static const char str_target_slash[] = "/";                /* 17EF */
static const char str_target_move_left[] = "MOVE LEFT:";   /* 17F1 */
static const char str_target_none[] = "NONE";              /* 17FC */
static const char str_target_weapon[] = "WEAPON:";         /* 1801 */

// OTC DGROUP 1796, g_target_race_names: the seven pointers target_info_draw copies to its stack:
// entry 4 is HALF ELF + 5 ("ELF", 17C6) and entry 6 HUMAN + 5 (its NUL, 17B7), the original's
// tails.
static const char *const target_race_names[RACES] = {
    str_target_race_human,    str_target_race_halfling,     str_target_race_half_elf,
    str_target_race_gnome,    str_target_race_half_elf + 5, str_target_race_dwarf,
    str_target_race_human + 5};

// OTC DGROUP 1809-19FF: the boxes and the attack's report (src/otc/OVL14.c). The "%s %s AND
// MISSES." and "%s %s %d TIME%s FOR %d DAMAGE." forms are the enemy's formats + 4, the plural "S"
// is "ATTACKS" + 6 (183B) and the singular "" HUMAN + 5 (17B7), as the original points.
static const char str_no_target_done[] = "NO TARGET SELECTED, DONE?"; /* 1809 */
static const char str_no_line_of_sight[] = "NO LINE OF SIGHT.";       /* 1823 */
static const char str_report_attacks[] = "ATTACKS";                   /* 1835 */
/* 183D */
static const char str_report_enemy_squad_hits[] = "THE SQUAD OF %sS %s %d TIME%s FOR %d DAMAGE.";
static const char str_report_enemy_hits[] = "THE %s %s %d TIME%s FOR %d DAMAGE.";       /* 186A */
static const char str_report_goes_down[] = " %s GOES DOWN.";                            /* 188D */
static const char str_report_squad_goes_down[] = " %d OF %s'S SQUAD GOES DOWN.";        /* 189C */
static const char str_report_injured[] = " %s IS INJURED.";                             /* 18B9 */
static const char str_report_squad_injured[] = " %d OF %s'S SQUAD ARE INJURED.";        /* 18C9 */
static const char str_report_unaffected[] = " %s IS UNAFFECTED.";                       /* 18E8 */
static const char str_report_squad_unaffected[] = " %d OF %s'S SQUAD ARE UNAFFECTED.";  /* 18FB */
static const char str_report_enemy_squad_misses[] = "THE %sS %s AND MISSES.";           /* 191D */
static const char str_report_enemy_misses[] = "THE %s %s AND MISSES.";                  /* 1934 */
static const char str_report_squad_hits[] = "%s'S SQUAD %s %d TIME%s FOR %d DAMAGE.";   /* 194A */
static const char str_report_the_killed[] = " THE %s IS KILLED.";                       /* 1971 */
static const char str_report_the_squad_killed[] = " %d OF THE %s ARE KILLED.";          /* 1984 */
static const char str_report_the_injured[] = " THE %s IS INJURED.";                     /* 199E */
static const char str_report_the_squad_injured[] = " %d of THE %sS ARE INJURED.";       /* 19B2 */
static const char str_report_squad_misses[] = "%s'S SQUAD %s AND MISSES.";              /* 19CE */
static const char str_report_the_unaffected[] = " THE %s IS UNAFFECTED.";               /* 19E8 */
static const char str_report_the_squad_unaffected[] = " %d of THE %sS ARE UNAFFECTED."; /* 19FF */

// ------------------------------------------------------------------------------ helpers

// The original's 16-bit word of v, read as signed (CODE_GUIDELINE §Data).
static int16_t target_s16(int32_t v)
{
    uint16_t u = (uint16_t)((uint32_t)v & 0xFFFFu);
    return u < 0x8000u ? (int16_t)u : (int16_t)((int32_t)u - 0x10000);
}

// A 32-bit word read as signed in the same way.
static int32_t target_s32(uint32_t v)
{
    return v < 0x80000000u ? (int32_t)v : (int32_t)((int64_t)v - 0x100000000LL);
}

// The original's |v| in 16 bits, (v ^ s) - s with s the sign word (cwd).
static int16_t target_abs16(int16_t v)
{
    int32_t s = v < 0 ? -1 : 0;
    return target_s16(((int32_t)v ^ s) - s);
}

// TA-1.0.1.10 AD-12 (c) (CP_306 D-7's rule; CP_312 C-4): c's name when it holds a NUL in its 26
// bytes, else proc_fatal(FATAL_PORT, 0, fn) before a format reads past the field. Port-only,
// untraced.
static const char *target_name(const CHARACTER *c, const char *fn)
{
    if (memchr(c->name, '\0', sizeof c->name) == NULL) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    return c->name;
}

// The bar's value (CP_312 D-6): otc_panel.c's formula, copied, ((hp x 46h) << 12) / hp_max >> 12
// in 32 bits (LXMUL@, LXLSH@, LDIV@, LXRSH@): the product and the shift wrap in 32 bits, the
// quotient truncates and keeps its low 32 bits, the shift right is a floor. hp_max is not 0.
static int32_t target_bar_value(int16_t hp, int16_t hp_max)
{
    uint32_t scaled = ((uint32_t)(int32_t)hp * (uint32_t)BAR_W) << 12;
    int64_t quotient = (int64_t)target_s32(scaled) / hp_max;
    int32_t q = target_s32((uint32_t)((uint64_t)quotient & 0xFFFFFFFFu));
    int64_t v = q >= 0 ? (int64_t)q / 4096 : -((-(int64_t)q + 4095) / 4096);
    return (int32_t)v;
}

// [DR-1.0.1 #312] The target's hit-point bar (CP_312 B-1, D-6): GD-1.0.1 PD-64, widened to OTC's
// copy (amended 2026-12-07, #312): a maximum of 0, where LDIV@ raised "Divide error", gives the
// full green bar (colour 2, fill 46h) while hp > 0, else the empty red one (4, 0). Otherwise the
// formula: colour 2 above 30, 0Eh above 15, else 4, on the 32-bit value; the fill its low word.
static void target_bar(int16_t hp, int16_t hp_max, int16_t *color, int16_t *fill)
{
    if (hp_max == 0) {
        *color = hp > 0 ? BAR_GREEN : BAR_RED;
        *fill = hp > 0 ? BAR_W : 0;
        return;
    }
    int32_t v = target_bar_value(hp, hp_max);
    *color = (int16_t)(v > BAR_GREEN_ABOVE    ? BAR_GREEN
                       : v > BAR_YELLOW_ABOVE ? BAR_YELLOW
                                              : BAR_RED);
    *fill = target_s16(v);
}

// The sound with the sound on (C12's mel_sound_play).
static void target_sound(uint8_t sound)
{
    if (g_prefs.sound != 0) {
        mel_sound_play(sound, SOUND_VOLUME, SOUND_PAN);
    }
}

// One draw from g_rand scaled to sides, as the original's rand() x sides / 8000h (CP_312 D-8;
// otc_panel.c's).
static int16_t report_rand(int16_t sides)
{
    return (int16_t)((int32_t)brand_rand(&g_rand) * sides / 0x8000);
}

// ------------------------------------------------------------------------------ the rules

// [DR-1.0.1 #312] A click inside the view, 7 < x < B0h and 6 < y < 97h, on the cell ((x - 8) / 24,
// (y - 8) / 24) of the view (C's truncation, the original's idiv, so y 7 gives the view's first
// row: GD-1.0.1 §13, kept): taken when its column and row each lie within range of the active
// figure's, its column past margin (the only edge test: kept), and it is not blocking (1), not a
// locked closed door (2 and 10h without 20h), and visible (4); then *x, *y (CP_312 C-2). A map of
// width 0, LDIV's divide error, is proc_fatal(FATAL_PORT, 0, "target_click_to_cell") before the
// division (AD-12 (b)); the cell through the accessor (AD-12 (c)). A rule function on s
// (TA-1.0.1.10 §4.11). Original: OTC target_click_to_cell (OVL14:0000)
void target_click_to_cell(const OtcState *s, int16_t *x, int16_t *y, INPUT_EVENT *ev, int16_t range)
{
    SJ_TRACE_FN();
    const char *fn = "target_click_to_cell";
    if (ev->x <= VIEW_X1 || ev->x >= VIEW_X2 || ev->y <= VIEW_Y1 || ev->y >= VIEW_Y2) {
        return;
    }
    int16_t w = (int16_t)s->map->h.width;
    if (w == 0) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    int16_t cx = target_s16((ev->x - VIEW_ORIGIN) / CELL_PX + s->view_cell % w);
    int16_t cy = target_s16((ev->y - VIEW_ORIGIN) / CELL_PX + s->view_cell / w);
    if (target_abs16(target_s16((int32_t)cx - s->active_pos->x)) > range ||
        target_abs16(target_s16((int32_t)cy - s->active_pos->y)) > range || cx <= s->margin) {
        return;
    }
    uint8_t f = deck_oml_cell(s->map, (int32_t)cx + (int32_t)cy * w, fn)->flags;
    if ((f & CELL_BLOCKS) != 0) {
        return;
    }
    if ((f & CELL_DOOR) != 0 && (f & CELL_OPEN) == 0 && (f & CELL_LOCKED) != 0) {
        return;
    }
    if ((f & CELL_VISIBLE) == 0) {
        return;
    }
    *x = cx;
    *y = cy;
}

// [DR-1.0.1 #312] The active figure turned towards (x, y) (CP_312 C-2): dx, dy from its cell in 16
// bits; dx < 0: up (0) when dy < 0 and -dy > dx, down (1) when dy >= 0 and dy > dx, else left (2);
// dx >= 0: likewise with right (3) for left. dx is compared signed, not as |dx|, so a cell to the
// west turns it up or down: left needs dy -32768, never formed (GD-1.0.1 §13, P5.63's "never
// left", kept). A rule function on s, writing *s->active_pos (TA-1.0.1.10 §4.11). Original: OTC
// active_face_cell (OVL14:016B)
void active_face_cell(OtcState *s, int16_t x, int16_t y)
{
    SJ_TRACE_FN();
    FIGURE_POS *p = s->active_pos;
    int16_t dx = target_s16((int32_t)x - p->x);
    int16_t dy = target_s16((int32_t)y - p->y);
    uint8_t side_facing = dx < 0 ? FACING_LEFT : FACING_RIGHT;
    if (dy < 0) {
        p->facing = target_s16(-(int32_t)dy) > dx ? FACING_UP : side_facing;
    } else {
        p->facing = dy > dx ? FACING_DOWN : side_facing;
    }
}

// [DR-1.0.1 #312] The first figure at (x, y) on the active figure's level that fits mode against
// the order figure's side (deck_target_fits; mode 2 the other side, 3 and 5 its own, 5 also
// unconscious ones), of figures 0 to figure_count - 1, the deck not compared: *fig, and its member
// 0's record (figure_member_read: the caller frees it); none: NULL, *fig untouched (CP_312 C-2).
// The order's figure through deck_order_side (AD-12 (c)). A rule function on s (TA-1.0.1.10
// §4.11). Original: OTC target_figure_at (OVL14:0202)
CHARACTER *target_figure_at(const OtcState *s, FIGURE **fig, int16_t x, int16_t y, int16_t mode)
{
    SJ_TRACE_FN();
    uint8_t side = deck_order_side(s, "target_figure_at");
    int16_t level = s->active_pos->level;
    for (int16_t i = 0; i < s->figure_count; i++) {
        FIGURE *f = &s->figures[i];
        if (deck_target_fits(f, mode, side, level) && f->pos.x == x && f->pos.y == y) {
            *fig = f;
            return figure_member_read(s, f, 0);
        }
    }
    return NULL;
}

// [DR-1.0.1 #312] 1 when nothing opaque lies between (x1, y1) and (x2, y2) (CP_312 C-2, D-5): cells
// at most one apart on each axis always; else a stack LINE_STEP, zeroed, from 24 x the one cell to
// 24 x the other (16 bits), speed 1, line_step_init, then while line_step gives 0 and the result
// holds: the point's cell, col + (x - 24 col + 12) / 24 and row + (y - 24 row + 12) / 24 with the
// view's col and row (C's truncation, the original's idiv, so a point left of or above the view
// counts one cell towards it: GD-1.0.1 §13 line 511, kept), opaque (oml_flags_opaque) and not
// stairs (8) gives 0. A map of width 0 is proc_fatal(FATAL_PORT, 0, "combat_line_of_sight")
// before the first division (AD-12 (b)); the cell through the accessor (AD-12 (c)). [DR-1.0.1
// #319] A cell whose linear index lies outside the cells is not read and counts as see-through,
// so the line goes on (AD-12's #331 Clarified line; GD-1.0.1 RL-4; coding plan CP_319 D-9): no
// figure stands outside a level; a row-wrapped index inside the cells is read as before. A rule
// function on s (TA-1.0.1.10 §4.11). Original: OTC combat_line_of_sight (OVL14:032D)
int16_t combat_line_of_sight(const OtcState *s, int16_t x1, int16_t y1, int16_t x2, int16_t y2)
{
    SJ_TRACE_FN();
    const char *fn = "combat_line_of_sight";
    if (target_abs16(target_s16((int32_t)x1 - x2)) <= 1 &&
        target_abs16(target_s16((int32_t)y1 - y2)) <= 1) {
        return 1;
    }
    LINE_STEP line;
    memset(&line, 0, sizeof line);
    line.x1 = target_s16((int32_t)x1 * CELL_PX);
    line.y1 = target_s16((int32_t)y1 * CELL_PX);
    line.x2 = target_s16((int32_t)x2 * CELL_PX);
    line.y2 = target_s16((int32_t)y2 * CELL_PX);
    line.speed = 1;
    line_step_init(&line);
    int16_t result = 1;
    while (line_step(&line) == 0 && result != 0) {
        int16_t w = (int16_t)s->map->h.width;
        if (w == 0) {
            proc_fatal(FATAL_PORT, 0, fn);
        }
        int16_t col = (int16_t)(s->view_cell % w);
        int16_t row = (int16_t)(s->view_cell / w);
        int16_t px = target_s16((int32_t)line.x - (int32_t)col * CELL_PX + CELL_HALF);
        int16_t py = target_s16((int32_t)line.y - (int32_t)row * CELL_PX + CELL_HALF);
        int16_t cx = target_s16((int32_t)col + px / CELL_PX);
        int16_t cy = target_s16((int32_t)row + py / CELL_PX);
        int32_t index = (int32_t)cx + (int32_t)cy * w;
        // [DR-1.0.1 #319] AD-12's #331 line (CP_319 D-9): outside the cells, see-through.
        if (index >= 0 && index < (int32_t)w * (int32_t)s->map->h.height) {
            uint8_t flags = deck_oml_cell(s->map, index, fn)->flags;
            if (oml_flags_opaque(flags) != 0 && (flags & CELL_STAIRS) == 0) {
                result = 0;
            }
        }
    }
    return result;
}

// ------------------------------------------------------------------------------ the panel

// [DR-1.0.1 #312] The target's panel right of the map (CP_312 C-2, D-6): bwood at (184, 106); when
// a figure that fits mode stands under the cursor (target_figure_present), its member 0's record
// (target_figure_at): the name (0Bh); ours only "<race> <class>" and "AC: <10 - ac_bonus>"; "HIT
// POINTS:" with hp "/" hp_max for ours without hp_bars, else the 70-pixel bar (target_bar: GD-1.0.1
// PD-64 at a maximum of 0); "MOVE LEFT:" "NONE" when the active combatant has no moves, else the
// target's move twice for ours without hp_bars, else a full bar; "WEAPON:" and the active
// combatant's weapon (GD-1.0.1 §13, P5.63: the active's moves and weapon, kept); the condition
// line when not empty; the record freed. Into the panel area with no save-under (AD-13). A race
// past the seven names (side 0) and a name with no NUL are proc_fatal(FATAL_PORT, 0,
// "target_info_draw") before the drawing (AD-12 (c)). Original: OTC target_info_draw (OVL14:04C1)
void target_info_draw(int16_t mode)
{
    SJ_TRACE_FN();
    const char *fn = "target_info_draw";
    msh_draw(g_otc.bwood, PANEL_BWOOD_X, PANEL_BWOOD_Y);
    if (target_figure_present(&g_otc, mode, g_otc.target_x, g_otc.target_y) == 0) {
        return;
    }
    FIGURE *fig = NULL;
    CHARACTER *c = target_figure_at(&g_otc, &fig, g_otc.target_x, g_otc.target_y, mode);
    if (c == NULL) {
        return;
    }
    const char *name = target_name(c, fn);
    bool ours = fig->side == 0;
    if (ours && c->race >= RACES) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    text_draw_shadowed(PANEL_X, PANEL_NAME_Y, COLOR_NAME, name);
    if (ours) {
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_target_race_class_fmt,
                 target_race_names[c->race], class_name(c->class_bits));
        text_draw_shadowed(PANEL_X, PANEL_RACE_Y, COLOR_TEXT, g_sprintf_buf);
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_target_ac_fmt,
                 AC_BASE - (int)c->ac_bonus);
        text_draw_shadowed(PANEL_AC_X, PANEL_RACE_Y, COLOR_TEXT, g_sprintf_buf);
    }
    text_draw_shadowed(PANEL_X, PANEL_HP_Y, COLOR_TEXT, str_target_hit_points);
    if (g_prefs.hp_bars == 0 && ours) {
        text_draw_shadowed(PANEL_HP_SLASH_X, PANEL_HP_Y, COLOR_TEXT, str_target_slash);
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_target_ac_fmt + 4, (int)c->hp);
        text_draw_shadowed(PANEL_HP_X, PANEL_HP_Y, COLOR_TEXT, g_sprintf_buf);
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_target_ac_fmt + 4, (int)c->hp_max);
        text_draw_shadowed(PANEL_HP_MAX_X, PANEL_HP_Y, COLOR_TEXT, g_sprintf_buf);
    } else {
        int16_t color = 0;
        int16_t fill = 0;
        target_bar(c->hp, c->hp_max, &color, &fill);
        gui_draw_bar(PANEL_BAR_X, PANEL_HP_Y, color, BAR_W, fill);
    }
    text_draw_shadowed(PANEL_X, PANEL_MOVE_Y, COLOR_TEXT, str_target_move_left);
    if (g_otc.moves == 0) {
        text_draw_shadowed(PANEL_BAR_X, PANEL_MOVE_Y, COLOR_TEXT, str_target_none);
    } else if (g_prefs.hp_bars == 0 && ours) {
        text_draw_shadowed(PANEL_MOVE_SLASH_X, PANEL_MOVE_Y, COLOR_TEXT, str_target_slash);
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_target_ac_fmt + 4, (int)c->move);
        text_draw_shadowed(PANEL_MOVE_X, PANEL_MOVE_Y, COLOR_TEXT, g_sprintf_buf);
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_target_ac_fmt + 4, (int)c->move);
        text_draw_shadowed(PANEL_MOVE_MAX_X, PANEL_MOVE_Y, COLOR_TEXT, g_sprintf_buf);
    } else {
        gui_draw_bar(PANEL_BAR_X, PANEL_MOVE_Y, BAR_GREEN, BAR_W, BAR_W);
    }
    text_draw_shadowed(PANEL_X, PANEL_WEAPON_Y, COLOR_TEXT, str_target_weapon);
    text_draw_shadowed(PANEL_WEAPON_X, PANEL_WEAPON_Y, COLOR_WEAPON, g_otc.weapon_name);
    (void)char_status_text(c, g_sprintf_buf);
    if (g_sprintf_buf[0] != '\0') {
        text_draw_shadowed(PANEL_X, PANEL_STATUS_Y, COLOR_STATUS, g_sprintf_buf);
    }
    mem_free(c, NULL);
}

// ------------------------------------------------------------------------------ the cursors

// The view one row up: view_row - 1 while above 1, else the view cell one row up (16 bits).
static void cursor_view_up(void)
{
    if (g_otc.view_row < VIEW_ROW_TOP) {
        g_otc.view_cell = target_s16((int32_t)g_otc.view_cell - g_otc.map->h.width);
    } else {
        g_otc.view_row = target_s16((int32_t)g_otc.view_row - 1);
    }
}

// The view one row down: view_row + 1 while below 4, else the view cell one row down.
static void cursor_view_down(void)
{
    if (g_otc.view_row < VIEW_ROW_BOTTOM) {
        g_otc.view_row = target_s16((int32_t)g_otc.view_row + 1);
    } else {
        g_otc.view_cell = target_s16((int32_t)g_otc.view_cell + g_otc.map->h.width);
    }
}

// The view one column left: view_col - 1 while above 1, else the view cell one left.
static void cursor_view_left(void)
{
    if (g_otc.view_col < VIEW_COL_LEFT) {
        g_otc.view_cell = target_s16((int32_t)g_otc.view_cell - 1);
    } else {
        g_otc.view_col = target_s16((int32_t)g_otc.view_col - 1);
    }
}

// The view one column right: view_col + 1 while below 5, else the view cell one right.
static void cursor_view_right(void)
{
    if (g_otc.view_col < VIEW_COL_RIGHT) {
        g_otc.view_col = target_s16((int32_t)g_otc.view_col + 1);
    } else {
        g_otc.view_cell = target_s16((int32_t)g_otc.view_cell + 1);
    }
}

// [DR-1.0.1 #312] The cursor to (x + 1, y - 1) with the view scrolled (CP_312 C-2): the row part,
// *y - 1, the column part, *x + 1; no clamp (GD-1.0.1 §13, P5.63, kept). Original: OTC
// target_cursor_ne (OVL14:0807)
void target_cursor_ne(int16_t *x, int16_t *y)
{
    SJ_TRACE_FN();
    cursor_view_up();
    *y = target_s16((int32_t)*y - 1);
    cursor_view_right();
    *x = target_s16((int32_t)*x + 1);
}

// [DR-1.0.1 #312] To (x - 1, y - 1), as target_cursor_ne. Original: OTC target_cursor_nw
// (OVL14:0846)
void target_cursor_nw(int16_t *x, int16_t *y)
{
    SJ_TRACE_FN();
    cursor_view_up();
    *y = target_s16((int32_t)*y - 1);
    cursor_view_left();
    *x = target_s16((int32_t)*x - 1);
}

// [DR-1.0.1 #312] To (x + 1, y + 1), as target_cursor_ne. Original: OTC target_cursor_se
// (OVL14:0885)
void target_cursor_se(int16_t *x, int16_t *y)
{
    SJ_TRACE_FN();
    cursor_view_down();
    *y = target_s16((int32_t)*y + 1);
    cursor_view_right();
    *x = target_s16((int32_t)*x + 1);
}

// [DR-1.0.1 #312] To (x - 1, y + 1), as target_cursor_ne. Original: OTC target_cursor_sw
// (OVL14:08C4)
void target_cursor_sw(int16_t *x, int16_t *y)
{
    SJ_TRACE_FN();
    cursor_view_down();
    *y = target_s16((int32_t)*y + 1);
    cursor_view_left();
    *x = target_s16((int32_t)*x - 1);
}

// [DR-1.0.1 #312] y - 1 with the view's row part. Original: OTC target_cursor_n (OVL14:0903)
int16_t target_cursor_n(int16_t y)
{
    SJ_TRACE_FN();
    cursor_view_up();
    return target_s16((int32_t)y - 1);
}

// [DR-1.0.1 #312] y + 1 with the view's row part. Original: OTC target_cursor_s (OVL14:092B)
int16_t target_cursor_s(int16_t y)
{
    SJ_TRACE_FN();
    cursor_view_down();
    return target_s16((int32_t)y + 1);
}

// [DR-1.0.1 #312] x - 1 with the view's column part. Original: OTC target_cursor_w (OVL14:0953)
int16_t target_cursor_w(int16_t x)
{
    SJ_TRACE_FN();
    cursor_view_left();
    return target_s16((int32_t)x - 1);
}

// [DR-1.0.1 #312] x + 1 with the view's column part. Original: OTC target_cursor_e (OVL14:0971)
int16_t target_cursor_e(int16_t x)
{
    SJ_TRACE_FN();
    cursor_view_right();
    return target_s16((int32_t)x + 1);
}

// ------------------------------------------------------------------------------ the choice

// The cursor's eight steps, each through its range check (CP_312 C-2), on g_otc.
static void step_nw(int16_t range)
{
    if (target_step_ok_nw(&g_otc, g_otc.target_x, g_otc.target_y, range) != 0) {
        target_cursor_nw(&g_otc.target_x, &g_otc.target_y);
    }
}

static void step_n(int16_t range)
{
    if (target_step_ok_n(&g_otc, g_otc.target_x, g_otc.target_y, range) != 0) {
        g_otc.target_y = target_cursor_n(g_otc.target_y);
    }
}

static void step_ne(int16_t range)
{
    if (target_step_ok_ne(&g_otc, g_otc.target_x, g_otc.target_y, range) != 0) {
        target_cursor_ne(&g_otc.target_x, &g_otc.target_y);
    }
}

static void step_w(int16_t range)
{
    if (target_step_ok_w(&g_otc, g_otc.target_x, g_otc.target_y, range) != 0) {
        g_otc.target_x = target_cursor_w(g_otc.target_x);
    }
}

static void step_e(int16_t range)
{
    if (target_step_ok_e(&g_otc, g_otc.target_x, g_otc.target_y, range) != 0) {
        g_otc.target_x = target_cursor_e(g_otc.target_x);
    }
}

static void step_sw(int16_t range)
{
    if (target_step_ok_sw(&g_otc, g_otc.target_x, g_otc.target_y, range) != 0) {
        target_cursor_sw(&g_otc.target_x, &g_otc.target_y);
    }
}

static void step_s(int16_t range)
{
    if (target_step_ok_s(&g_otc, g_otc.target_x, g_otc.target_y, range) != 0) {
        g_otc.target_y = target_cursor_s(g_otc.target_y);
    }
}

static void step_se(int16_t range)
{
    if (target_step_ok_se(&g_otc, g_otc.target_x, g_otc.target_y, range) != 0) {
        target_cursor_se(&g_otc.target_x, &g_otc.target_y);
    }
}

// The select (5 or Enter; CP_312 C-2, D-7): no line of sight from the active figure: "NO LINE OF
// SIGHT." (B0h) and the dispatch reset, result kept. Else done and 1; mode 0 stops there; else
// with no fitting figure under the cursor "NO TARGET SELECTED, DONE?" (B0h): yes 0, no 1 and not
// done, then the dispatch reset; with 1, *target from target_figure_at (*figure with it). The
// figure faces the cursor on every path past the line of sight, a "yes" too (kept). Returns the
// new result.
static int16_t select_at_cursor(int16_t mode, int16_t result, CHARACTER **target, FIGURE **figure,
                                bool *done)
{
    int16_t tx = g_otc.target_x;
    int16_t ty = g_otc.target_y;
    if (combat_line_of_sight(&g_otc, g_otc.active_pos->x, g_otc.active_pos->y, tx, ty) == 0) {
        gui_message_box(str_no_line_of_sight, COLOR_BOX, 0, 0);
        gui_dispatch(g_otc.target_buttons, NULL, NULL, -1);
        return result;
    }
    *done = true;
    result = 1;
    if (mode != MODE_ANY) {
        if (target_figure_present(&g_otc, mode, tx, ty) == 0) {
            int16_t yes = gui_confirm_box(str_no_target_done, COLOR_BOX);
            if (yes == 0) {
                *done = false;
            }
            result = yes == 0 ? 1 : 0;
            gui_dispatch(g_otc.target_buttons, NULL, NULL, -1);
        }
        if (result != 0) {
            *target = target_figure_at(&g_otc, figure, tx, ty, mode);
        }
    }
    active_face_cell(&g_otc, tx, ty);
    return result;
}

// The main panel back (the exit's, and range 0's): the dispatch reset, the colours 30h/34h/3Dh,
// the panel drawn under a hidden cursor.
static void select_main_panel(void)
{
    gui_dispatch(g_otc.main_buttons, NULL, NULL, -1);
    mouse_hide();
    gui_set_colors(GUI_LIGHT_OTC, GUI_FACE_OTC, GUI_DARK_OTC);
    deck_combat_panel_draw(g_otc.main_buttons);
    mouse_show();
}

// [DR-1.0.1 #312] Choosing a target (CP_312 C-2, C-3, D-7): *target and *figure cleared. Range 0:
// the active figure's own (target_figure_at, mode 3) and the main panel, 1. Else the view kept,
// target_mode 1, the target panel (TARGET.BTN's buttons, B0h/B7h/BFh), the cursor on the active
// figure's cell, then target_search from it (mode 4 instead becomes 1, no search), whose result is
// unused (the original's register is set on every exit), and the view centred. Each tick: an event
// or a held control goes through the dispatch; a result of 0 on a left press is a click
// (target_click_to_cell, then the view centred); buttons 14h-1Ch step NW, N, NE, W, select, E, SW,
// S, SE, 1Dh (EXIT) ends with 0. Then, separately, a key: Home, Up, PgUp, Left, Right, End, Down,
// PgDn and '7', '9', '1', '3' step, Enter selects, ESC ends with 0; so '1', '3', '7' and '9' step
// twice, by their button and their key (CP_312 C-3, kept). Then the animations with button_anims,
// the map, the dressings, the animations, the figures, the cursor's mark (F0h), the target's panel,
// the mouse and the view presented. At the end the view as kept, target_mode 0 and the main panel
// (30h/34h/3Dh). The result starts at 0. The boxes open with no other box open (AD-13). Original:
// OTC combat_target_select (OVL14:098F)
int16_t combat_target_select(int16_t mode, int16_t range, CHARACTER **target, FIGURE **figure)
{
    SJ_TRACE_FN();
    *target = NULL;
    *figure = NULL;
    if (range == 0) {
        *target = target_figure_at(&g_otc, figure, g_otc.active_pos->x, g_otc.active_pos->y,
                                   MODE_OWN_SIDE);
        select_main_panel();
        return 1;
    }
    int16_t view_cell = g_otc.view_cell;
    int16_t view_row = g_otc.view_row;
    int16_t view_col = g_otc.view_col;
    g_otc.target_mode = 1;
    gui_dispatch(g_otc.target_buttons, NULL, NULL, -1);
    mouse_hide();
    gui_set_colors(GUI_LIGHT, GUI_FACE, GUI_DARK);
    deck_combat_panel_draw(g_otc.target_buttons);
    mouse_show();
    g_otc.target_x = g_otc.active_pos->x;
    g_otc.target_y = g_otc.active_pos->y;
    if (mode == MODE_NO_SEARCH) {
        mode = MODE_ANY_NO_SEARCH;
    } else {
        (void)target_search(&g_otc, mode, &g_otc.target_x, &g_otc.target_y,
                            (int16_t)g_otc.active_pos->facing, range, g_otc.active_pos->level);
    }
    combat_view_center(g_otc.target_x, g_otc.target_y);
    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    GUI_RESULT res;
    memset(&res, 0, sizeof res);
    int16_t result = 0;
    bool done = false;
    while (!done) {
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        mouse_cursor_erase();
        if (input_get(&ev) != 0 || g_gui_state != 0) {
            if (gui_dispatch(g_otc.target_buttons, &res, &ev, g_otc.target_buttons->id) == 0) {
                if (ev.type == EV_PRESS) {
                    target_click_to_cell(&g_otc, &g_otc.target_x, &g_otc.target_y, &ev, range);
                    combat_view_center(g_otc.target_x, g_otc.target_y);
                }
            } else {
                uint16_t which = (uint16_t)((uint16_t)res.id - BTN_FIRST);
                if (which < BTN_SPAN) {
                    switch (which) {
                    case BTN_NW:
                        step_nw(range);
                        break;
                    case BTN_N:
                        step_n(range);
                        break;
                    case BTN_NE:
                        step_ne(range);
                        break;
                    case BTN_W:
                        step_w(range);
                        break;
                    case BTN_SELECT:
                        result = select_at_cursor(mode, result, target, figure, &done);
                        break;
                    case BTN_E:
                        step_e(range);
                        break;
                    case BTN_SW:
                        step_sw(range);
                        break;
                    case BTN_S:
                        step_s(range);
                        break;
                    case BTN_SE:
                        step_se(range);
                        break;
                    default: // BTN_EXIT
                        done = true;
                        result = 0;
                        break;
                    }
                }
            }
            if (ev.type == EV_KEY) {
                switch (ev.code) {
                case KEY_HOME:
                case KEY_7:
                    step_nw(range);
                    break;
                case KEY_UP:
                    step_n(range);
                    break;
                case KEY_PGUP:
                case KEY_9:
                    step_ne(range);
                    break;
                case KEY_LEFT:
                    step_w(range);
                    break;
                case KEY_RIGHT:
                    step_e(range);
                    break;
                case KEY_END:
                case KEY_1:
                    step_sw(range);
                    break;
                case KEY_DOWN:
                    step_s(range);
                    break;
                case KEY_PGDN:
                case KEY_3:
                    step_se(range);
                    break;
                case KEY_ENTER:
                    result = select_at_cursor(mode, result, target, figure, &done);
                    break;
                case KEY_ESC:
                    done = true;
                    result = 0;
                    break;
                default:
                    break;
                }
            }
        }
        if (g_prefs.button_anims != 0) {
            gui_update_anims(g_otc.target_buttons);
        }
        map_draw_tiles(g_otc.map, g_otc.tile_lib, g_otc.view_cell);
        map_draw_dressings(g_otc.map, g_otc.dress_lib, g_otc.view_cell);
        map_draw_danims(g_otc.map, g_otc.tnm_lib, g_otc.view_cell);
        figures_draw(g_otc.icon_lib, g_otc.view_cell);
        map_draw_target_mark(COLOR_MARK, g_otc.target_x, g_otc.target_y);
        target_info_draw(mode);
        mouse_cursor_draw();
        drawbuf_mark_dirty(&g_otc.view_rect);
        drawbuf_present();
    }
    g_otc.view_cell = view_cell;
    g_otc.view_row = view_row;
    g_otc.view_col = view_col;
    g_otc.target_mode = 0;
    select_main_panel();
    return result;
}

// ------------------------------------------------------------------------------ the report

// The hits' plural: "" for one, else "S" (CP_312 C-2).
static const char *report_plural(int16_t hits)
{
    return hits < 2 ? str_target_race_human + 5 : str_report_attacks + 6;
}

// The report's first line (CP_312 C-2): a miss or the hits, in the single form for an attacker of
// one member, else the squad form; ours or the enemy's formats (0Fh).
static void report_attack_line(const ATTACK_RESULT *r, const FIGURE *attacker, const char *an,
                               bool ours)
{
    bool single = attacker->members < 2;
    if (r->damage == 0) {
        const char *fmt = ours ? (single ? str_report_enemy_misses + 4 : str_report_squad_misses)
                               : (single ? str_report_enemy_misses : str_report_enemy_squad_misses);
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, fmt, an, r->verb);
    } else {
        const char *fmt = ours ? (single ? str_report_enemy_hits + 4 : str_report_squad_hits)
                               : (single ? str_report_enemy_hits : str_report_enemy_squad_hits);
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, fmt, an, r->verb, (int)r->hits,
                 report_plural(r->hits), (int)r->damage);
    }
    combat_message(g_sprintf_buf, COLOR_MESSAGE);
}

// A second line: the single form (the target's name) for a target of one member, else the squad
// form (count, name); in color.
static void report_target_line(const FIGURE *target, const char *single_fmt, const char *squad_fmt,
                               int16_t count, const CHARACTER *t, int16_t color)
{
    const char *tn = target_name(t, "attack_result_report");
    if (target->members < 2) {
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, single_fmt, tn);
    } else {
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, squad_fmt, (int)count, tn);
    }
    combat_message(g_sprintf_buf, color);
}

// [DR-1.0.1 #312] An attack's outcome (CP_312 C-2, D-8): the attacker's and the target's member 0
// read; killed, injured and unaffected each clamped to the target's alive (signed); a verb under 3
// characters becomes "ATTACKS". With animate: no damage with damage dice: a missile (use bit 0)
// sound 1Ch, projectile_anim_play(attacker, target, 0Dh), sound 1Dh; melee 1Dh; damage: melee one
// draw (made with the sound off too: kept), sound 1Eh + rand(4); a missile sound 1Ch and
// projectile_anim_play(..., 0). With report: ours: the miss or the hits (0Fh); after hits, killed
// (" THE %s IS KILLED." / squad, E0h) or else injured (0Eh); after a miss or hits, unaffected
// (0Eh; the squad form prints injured: kept). The enemy's: the "THE ..." forms, " %s GOES DOWN." /
// squad, injured, and unaffected after hits only (kept). Then killed gives the target's death
// sound; both records freed; the target's unconscious (0 >= hp > -10), alive (hp > 0) and able (no
// disabling condition, hp > 0) recounted over its members, each record freed (figure_member_read
// never returns NULL, so the original's test is dead and dropped). A name with no NUL is
// proc_fatal(FATAL_PORT, 0, "attack_result_report") before its format (AD-12 (c)). Original: OTC
// attack_result_report (OVL14:1140)
void attack_result_report(ATTACK_RESULT *r, ITEM *weapon, FIGURE *attacker, FIGURE *target)
{
    SJ_TRACE_FN();
    CHARACTER *a = figure_member_read(&g_otc, attacker, 0);
    CHARACTER *t = figure_member_read(&g_otc, target, 0);
    int16_t alive = (int16_t)target->alive;
    if (alive < r->killed) {
        r->killed = alive;
    }
    if (alive < r->injured) {
        r->injured = alive;
    }
    if (alive < r->unaffected) {
        r->unaffected = alive;
    }
    if (memchr(r->verb, '\0', VERB_MIN) != NULL) {
        memcpy(r->verb, str_report_attacks, sizeof str_report_attacks);
    }
    if (r->animate != 0) {
        bool missile = (weapon->use & USE_MISSILE) != 0;
        if (r->damage == 0) {
            if (weapon->damage_sm.count != 0) {
                if (!missile) {
                    target_sound(SOUND_MISS);
                } else {
                    target_sound(SOUND_MISSILE);
                    (void)projectile_anim_play(attacker->pos.x, attacker->pos.y, target->pos.x,
                                               target->pos.y, PROJECTILE_MISS);
                    target_sound(SOUND_MISS);
                }
            }
        } else if (!missile) {
            int16_t draw = report_rand(HIT_SOUNDS);
            target_sound((uint8_t)(draw + SOUND_HIT));
        } else {
            target_sound(SOUND_MISSILE);
            (void)projectile_anim_play(attacker->pos.x, attacker->pos.y, target->pos.x,
                                       target->pos.y, PROJECTILE_HIT);
        }
    }
    if (r->report != 0) {
        g_sprintf_buf[0] = '\0';
        bool ours = attacker->side == 0;
        report_attack_line(r, attacker, target_name(a, "attack_result_report"), ours);
        if (r->damage != 0) {
            if (r->killed != 0) {
                report_target_line(target, ours ? str_report_the_killed : str_report_goes_down,
                                   ours ? str_report_the_squad_killed : str_report_squad_goes_down,
                                   r->killed, t, COLOR_KILLED);
            } else if (r->injured != 0) {
                report_target_line(target, ours ? str_report_the_injured : str_report_injured,
                                   ours ? str_report_the_squad_injured : str_report_squad_injured,
                                   r->injured, t, COLOR_INJURED);
            }
        }
        if (r->unaffected != 0 && (ours || r->damage != 0)) {
            report_target_line(target, ours ? str_report_the_unaffected : str_report_unaffected,
                               ours ? str_report_the_squad_unaffected : str_report_squad_unaffected,
                               r->injured, t, COLOR_INJURED);
        }
    }
    if (r->killed != 0) {
        combat_death_sound(t);
    }
    mem_free(t, NULL);
    mem_free(a, NULL);
    target->unconscious = 0;
    target->alive = 0;
    target->able = 0;
    for (int16_t m = 0; m < (int16_t)target->members; m++) {
        CHARACTER *c = figure_member_read(&g_otc, target, m);
        if (c->hp < 1 && c->hp > HP_DEAD) {
            target->unconscious = (uint8_t)(target->unconscious + 1);
        }
        if (c->hp > 0) {
            target->alive = (uint8_t)(target->alive + 1);
        }
        if (char_disabling_condition(c) == 0 && c->hp > 0) {
            target->able = (uint8_t)(target->able + 1);
        }
        mem_free(c, NULL);
    }
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
