// [DR-1.0.1 #225] [DR-1.0.1 #229] game/space: the combat panels (TA-1.0.1.8 §4.4, AD-1, AD-17,
// AD-18; IP-1.0.1.8 T-2.3, T-3.2; coding plan CP_225 D-6, D-7; CP_229 D-3): combat_panel_setup,
// with the two labels only it reads (str_radar is space_internal.h's: crew_heal_travel_days reads
// its tail), and #229's combat_panel_draw (str_panel_number_fmt is space_internal.h's: speed_text
// reads it too). SJ_decomp src/sf3/CODE_09FC.c, CODE_04E5.c and SF3's disassembly (linear
// 1A291-1A367, 163BE-168D6); docs/game/sf3-navigation.md "Combat instruments, rest, rewards";
// docs/game/sf3-travel.md "Combat (the resident part)".
// [DR-1.0.1 #235] T-4.1 adds the two panels' presses and the rumour pick (TA-1.0.1.8 §4.1, §4.4,
// §4.6, §12 seam 3, AD-4, AD-17, AD-18; GD-1.0.1 RL-1, RL-8, Q-15, §13 "The ram aim"; IP-1.0.1.8
// T-4.1; coding plan CP_235 D-1): combat_button_press and nspace_button_press, which print or call
// printing functions, so they read g_world and g_party and draw from g_rand, and rumor_pick_index,
// a rule function on a caller's World and stream, with the eleven strings only they read. SJ_decomp
// src/sf3/OVL37.c and SF3's disassembly (linear 79500-7958D, 799C0-79EF8); docs/game/sf3-crew.md
// "The button panels", "RAM and SHEAR", "The rumour pick", "Quirks".
#include "game/space/space.h"
#include "space_internal.h"

#include "engine/draw/draw.h"
#include "engine/gui/gui.h"
#include "engine/mem/mem.h"
#include "engine/proc/proc.h"
#include "engine/text/text.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/world/world.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// [DR-1.0.1 #229] Every buffer call below is bounded; the analyzer asks for Annex K's _s
// functions, which are not portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

SPACE_STRING(str_radar_speed, 6, "SPEED");     /* 06EC */
SPACE_STRING(str_radar_heading, 8, "HEADING"); /* 06F2 */

// combat_panel_setup's places (CP_225 F-13): the radar at (B1h, 1Eh), the labels at 10Ch on rows
// 26h and 2Dh in C0h, our icon at (10Bh, 3Dh), the enemy's at (10Bh, 43h), the heading dot at
// (E1h, 1Eh); error_exit(8Eh).
enum {
    RADAR_X = 0xB1,
    RADAR_Y = 0x1E,
    LABEL_X = 0x10C,
    LABEL_SPEED_Y = 0x26,
    LABEL_HEADING_Y = 0x2D,
    LABEL_COLOR = 0xC0,
    ICON_X = 0x10B,
    ICON_OWN_Y = 0x3D,
    ICON_ENEMY_Y = 0x43,
    DOT_X = 0xE1,
    DOT_Y = 0x1E,
    ERROR_RADAR = 0x8E
};

// TA-1.0.1.8 §4.4 (CP_225 D-6; F-13): RADAR.MSH (NULL: error_exit(8Eh), behind C2's FATAL_FILE)
// drawn at (B1h, 1Eh) with saving 0; the labels SPEED and HEADING (text_draw_shadowed, C0h) with
// saving 1, which text drawing marks without a record; our ship's icon 0 and the enemy's icon 0
// with saving 0 (a NULL icon is FATAL_PORT before its draw: TA-1.0.1.8 AD-17 (a)); the radar freed;
// the heading dot at (E1h, 1Eh); saving left at 0 (TA-1.0.1.8 AD-18).
// Original: SF3 combat_panel_setup (CODE_09FC:02A1)
void combat_panel_setup(void)
{
    SJ_TRACE_FN();
    uint8_t *img = msh_load(str_radar);
    if (img == NULL) {
        error_exit(ERROR_RADAR);
    }
    g_drawbuf_erase_enabled = 0;
    msh_draw(img, RADAR_X, RADAR_Y);
    g_drawbuf_erase_enabled = 1;
    text_draw_shadowed(LABEL_X, LABEL_SPEED_Y, LABEL_COLOR, str_radar_speed);
    text_draw_shadowed(LABEL_X, LABEL_HEADING_Y, LABEL_COLOR, str_radar_heading);
    g_drawbuf_erase_enabled = 0;
    if (g_sf3.icon_own_ship[0] == NULL) {
        proc_fatal(FATAL_PORT, 0, "combat_panel_setup");
    }
    msh_draw(g_sf3.icon_own_ship[0], ICON_X, ICON_OWN_Y);
    g_drawbuf_erase_enabled = 0;
    if (g_sf3.icon_enemy_ship[0] == NULL) {
        proc_fatal(FATAL_PORT, 0, "combat_panel_setup");
    }
    msh_draw(g_sf3.icon_enemy_ship[0], ICON_X, ICON_ENEMY_Y);
    mem_free_wrapper(img, NULL);
    g_world.heading_dot.x = DOT_X;
    g_world.heading_dot.y = DOT_Y;
}

// [DR-1.0.1 #229] combat_panel_draw's places and colours (CP_229 F-6): the two number boxes in 94h
// and the numbers in C0h; the degrees' divisor (heading << 12 / 2D83h); the hull bars at 112h on
// rows 3Dh and 43h, 30 wide, red (4) below 15, else green (2); the weapon icons from (10Ch, 48h),
// 6 apart in a row of 5, rows 10 apart, ready with flags bits 6 and 7, the blink's five frames;
// the radar's centre (DDh, 1Fh), its icon offsets (-2, + 1Eh), its range (4000) and scales (123,
// 160); the heading dot's row offset (21h), its radii (21h, 1Bh) and colours (0, 2); the icons'
// eight directions (& 3FFh, >> 7) and their rounding (40h, 20h).
enum {
    BOX_COLOR = 0x94,
    NUMBER_COLOR = 0xC0,
    SPEED_X = 0x125,
    SPEED_Y = 0x26,
    HEADING_X = 0x10C,
    HEADING_Y = 0x35,
    DEGREE_DIVISOR = 0x2D83,
    FIX_SHIFT = 12,
    BAR_X = 0x112,
    BAR_OWN_Y = 0x3D,
    BAR_ENEMY_Y = 0x43,
    BAR_WIDTH = 0x1E,
    BAR_LOW = 15,
    BAR_RED = 4,
    BAR_GREEN = 2,
    WEAPONS = 10,
    WEAPON_X0 = 0x10C,
    WEAPON_Y0 = 0x48,
    WEAPON_ROW = 5,
    WEAPON_DX = 6,
    WEAPON_DY = 10,
    WEAPON_READY_BITS = 0xC0,
    BLINK_FRAMES = 5,
    RADAR_CX = 0xDD,
    RADAR_CY = 0x1F,
    RADAR_ICON_DX = -2,
    RADAR_ICON_DY = 0x1E,
    RADAR_RANGE = 4000,
    RADAR_X_SCALE = 123,
    RADAR_Y_SCALE = 160,
    DOT_ROW = 0x21,
    DOT_X_RADIUS = 0x21,
    DOT_Y_RADIUS = 0x1B,
    DOT_OLD_COLOR = 0,
    DOT_COLOR = 2,
    ANGLE_MASK = 0x3FF,
    ICON_SHIFT = 7,
    ENEMY_ICON_ROUND = 0x40,
    OWN_ICON_ROUND = 0x20
};

_Static_assert(sizeof g_world.game.weapons / sizeof g_world.game.weapons[0] == WEAPONS, "+3D2");
_Static_assert(sizeof g_sf3.icon_weapon_ready / sizeof g_sf3.icon_weapon_ready[0] == BLINK_FRAMES,
               "693A");

// [DR-1.0.1 #229] The 16- and 32-bit wraps the original's registers make, without an
// implementation-defined conversion (CODE_GUIDELINE; as sf3_view.c's).
static int16_t panel_s16(uint16_t v)
{
    return v < 0x8000u ? (int16_t)v : (int16_t)((int32_t)v - 0x10000);
}

static int32_t panel_s32(uint32_t v) { return v < 0x80000000u ? (int32_t)v : -(int32_t)~v - 1; }

// LXRSH@ by 12: arithmetic, rounding down, on the unsigned bits (no implementation-defined shift).
static int32_t panel_sar12(int32_t v)
{
    uint32_t u = (uint32_t)v;
    uint32_t r = (u >> FIX_SHIFT) | ((u & 0x80000000u) != 0u ? 0xFFF00000u : 0u);
    return panel_s32(r);
}

// [DR-1.0.1 #229] A rectangle filled (fill nonzero) and marked dirty (CP_229 F-6).
static void panel_rect(int16_t x1, int16_t y1, int16_t x2, int16_t y2, int fill)
{
    RECT r = {x1, y1, x2, y2};
    if (fill != 0) {
        gfx_fill_rect(&r);
    }
    drawbuf_mark_dirty(&r);
}

// [DR-1.0.1 #229] TA-1.0.1.8 AD-17 (a): an icon combat_panel_draw draws, NULL where the original
// drew through it, is FATAL_PORT before the draw (wildspace_screen_init refuses a NULL icon).
static void panel_icon(uint8_t *img, int16_t x, int16_t y)
{
    if (img == NULL) {
        proc_fatal(FATAL_PORT, 0, "combat_panel_draw");
    }
    msh_draw(img, x, y);
}

// [DR-1.0.1 #229] CP_229 F-6: a hull bar: v = LXRSH(LDIV(LXLSH(hull x 30, 12), hull_max), 12), the
// shift wrapping in 32 bits and the division truncating (no 80000000h / -1: hull x 30 is never
// 80000h modulo 100000h); red below 15 (signed 32-bit), else green; the fill the low word of v.
// TA-1.0.1.8 AD-17 (b): a hull_max of 0 is FATAL_PORT before its division.
static void panel_hull_bar(const SHIP *ship, int16_t y)
{
    if (ship->hull_max == 0) {
        proc_fatal(FATAL_PORT, 0, "combat_panel_draw");
    }
    int32_t p = panel_s32(((uint32_t)(int32_t)ship->hull * 30u) << FIX_SHIFT);
    int32_t v = panel_sar12((int32_t)((int64_t)p / ship->hull_max));
    gui_draw_bar(BAR_X, y, v < BAR_LOW ? BAR_RED : BAR_GREEN, BAR_WIDTH,
                 panel_s16((uint16_t)(uint32_t)v));
}

// [DR-1.0.1 #229] TA-1.0.1.8 §4.4 (CP_229 D-3, D-4; F-6): the combat instruments every combat
// frame, from g_world and g_sf3 (TA-1.0.1.8 §12 seam 3). status_panel_redraw 1; the two number
// boxes (123h, 25h)-(131h, 2Ah) and (10Ah, 34h)-(12Fh, 3Ch) filled in 94h and marked; "%d" of our
// speed shadowed at (125h, 26h) and of the heading in degrees ((heading zero-extended << 12) /
// 2D83h) at (10Ch, 35h), both in C0h; our hull bar on row 3Dh, then the enemy's on 43h, and
// (110h, 3Bh)-(132h, 4Ah) marked. On an odd frame_count other than weapon_blink_frame (all 32
// bits) the frame is stored and weapon_blink + 1, 5 back to 0. Each weapon with an id, saving 0,
// at ((i % 5) x 6 + 10Ch, (i / 5) x 10 + 48h): charges 0 broken; flags bits 6 and 7 both set
// icon_weapon_ready[weapon_blink]; else loading; saving 1 after. The radar: the enemy's in-cell
// offset from our ship (32-bit; the cells and system squares not compared), isqrt_long of the
// wrapped squares below 4000 (signed) draws icon_enemy_ship[((heading + 40h) & 3FFh) >> 7] at
// ((int16)(dx / 123) + DDh - 2, 1Fh - (int16)(dy / 160) + 1Eh), truncating, 16-bit sums. The old
// heading dot in colour 0 at (dot.x, dot.y + 21h), the new one in colour 2 at (DDh +
// LXRSH(fix_sin(heading) x 21h, 12), 1Fh - LXRSH(fix_cos(heading) x 1Bh, 12) + 21h), each marked;
// heading_dot that point less the 21h. Last our icon icon_own_ship[((heading + 20h) & 3FFh) >> 7]
// at (DBh, 3Dh); the original's store of B3h in DI is dead. TA-1.0.1.8 AD-18: the radar's and our
// icon are the frame's save-under records (one beyond 4000), each icon at most 36 bytes.
// TA-1.0.1.8 AD-17: a hull_max of 0 (b), a NULL icon drawn (a) and a weapon_blink above 4 at a
// ready weapon (c) are FATAL_PORT "combat_panel_draw" before the read; none is formed by the
// shipped game (game_new zeroes weapon_blink, which only this function writes, within 0-4).
// Original: SF3 combat_panel_draw (CODE_04E5:154E)
void combat_panel_draw(void)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &g_world.dgroup;
    SF3_GAME *g = &g_world.game;
    g_sf3.status_panel_redraw = 1;
    gfx_set_color(BOX_COLOR);
    panel_rect(0x123, 0x25, 0x131, 0x2A, 1);
    panel_rect(0x10A, 0x34, 0x12F, 0x3C, 1);
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_panel_number_fmt, d->ship_obj.speed);
    text_draw_shadowed(SPEED_X, SPEED_Y, NUMBER_COLOR, g_sprintf_buf);
    int16_t degrees =
        (int16_t)(((uint32_t)(uint16_t)d->ship_obj.heading << FIX_SHIFT) / DEGREE_DIVISOR);
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_panel_number_fmt, degrees);
    text_draw_shadowed(HEADING_X, HEADING_Y, NUMBER_COLOR, g_sprintf_buf);
    panel_hull_bar(&g->ship, BAR_OWN_Y);
    panel_hull_bar(&g->enemy, BAR_ENEMY_Y);
    panel_rect(0x110, 0x3B, 0x132, 0x4A, 0);
    if ((uint32_t)g_sf3.weapon_blink_frame != d->frame_count && (d->frame_count & 1u) != 0) {
        g_sf3.weapon_blink_frame = panel_s32(d->frame_count);
        g->weapon_blink = (uint8_t)(g->weapon_blink + 1u);
        if (g->weapon_blink == BLINK_FRAMES) {
            g->weapon_blink = 0;
        }
    }
    for (int i = 0; i < WEAPONS; i++) {
        const ITEM *it = &g->weapons[i];
        if (it->id == 0) {
            continue;
        }
        int16_t x = (int16_t)((i % WEAPON_ROW) * WEAPON_DX + WEAPON_X0);
        int16_t y = (int16_t)((i / WEAPON_ROW) * WEAPON_DY + WEAPON_Y0);
        g_drawbuf_erase_enabled = 0;
        if (it->charges == 0) {
            panel_icon(g_sf3.icon_weapon_broken, x, y);
        } else if ((it->flags & WEAPON_READY_BITS) != WEAPON_READY_BITS) {
            panel_icon(g_sf3.icon_weapon_loading, x, y);
        } else {
            if (g->weapon_blink >= BLINK_FRAMES) {
                proc_fatal(FATAL_PORT, 0, "combat_panel_draw");
            }
            panel_icon(g_sf3.icon_weapon_ready[g->weapon_blink], x, y);
        }
    }
    g_drawbuf_erase_enabled = 1;
    int32_t dx = panel_s32((uint32_t)d->enemy_obj.pos.x - (uint32_t)d->ship_obj.pos.x);
    int32_t dy = panel_s32((uint32_t)d->enemy_obj.pos.y - (uint32_t)d->ship_obj.pos.y);
    int32_t dist = panel_s32(isqrt_long((uint32_t)dx * (uint32_t)dx + (uint32_t)dy * (uint32_t)dy));
    if (dist < RADAR_RANGE) {
        uint16_t k =
            (uint16_t)((((uint16_t)d->enemy_obj.heading + ENEMY_ICON_ROUND) & ANGLE_MASK) >>
                       ICON_SHIFT);
        int16_t x =
            panel_s16((uint16_t)((uint16_t)(dx / RADAR_X_SCALE) + RADAR_CX + RADAR_ICON_DX));
        int16_t y =
            panel_s16((uint16_t)(RADAR_CY - (uint16_t)(dy / RADAR_Y_SCALE) + RADAR_ICON_DY));
        panel_icon(g_sf3.icon_enemy_ship[k], x, y);
    }
    POINT *dot = &g_world.heading_dot;
    int16_t old_row = panel_s16((uint16_t)((uint16_t)dot->y + DOT_ROW));
    gfx_set_color(DOT_OLD_COLOR);
    gfx_put_pixel(dot->x, old_row);
    panel_rect(dot->x, old_row, dot->x, old_row, 0);
    gfx_set_color(DOT_COLOR);
    int32_t sn = fix_sin(d->ship_obj.heading);
    int32_t cs = fix_cos(d->ship_obj.heading);
    int16_t nx =
        panel_s16((uint16_t)((uint16_t)(uint32_t)panel_sar12(sn * DOT_X_RADIUS) + RADAR_CX));
    int16_t ny =
        panel_s16((uint16_t)(RADAR_CY - (uint16_t)(uint32_t)panel_sar12(cs * DOT_Y_RADIUS)));
    int16_t row = panel_s16((uint16_t)((uint16_t)ny + DOT_ROW));
    gfx_put_pixel(nx, row);
    panel_rect(nx, row, nx, row, 0);
    dot->y = ny;
    dot->x = nx;
    uint16_t own =
        (uint16_t)((((uint16_t)d->ship_obj.heading + OWN_ICON_ROUND) & ANGLE_MASK) >> ICON_SHIFT);
    panel_icon(g_sf3.icon_own_ship[own], RADAR_CX + RADAR_ICON_DX, RADAR_CY + RADAR_ICON_DY);
}

// [DR-1.0.1 #235] The presses' strings (OVL37.c; SF3.bin, CP_235 F-10), this file their only
// reader; sf3_nav.c's "SIR" and "M'AAM" (1CCF, 1CD5) are other copies and stay its own.
SPACE_STRING(str_ram_too_small, 29, "ENEMY SHIP TOO SMALL TO RAM.");                  /* 4CCE */
SPACE_STRING(str_attempting_ram, 25, "ATTEMPTING TO RAM CAP'N!");                     /* 4CEB */
SPACE_STRING(str_ram_too_far, 39, "THE ENEMY SHIP IS TOO FAR AWAY TO RAM.");          /* 4D04 */
SPACE_STRING(str_ram_too_close, 36, "THE ENEMY SHIP IS TOO CLOSE TO RAM.");           /* 4D2B */
SPACE_STRING(str_no_ram_fmt, 39, "BUT, %s. THIS SHIP DOESN'T HAVE A RAM.");           /* 4D4F */
SPACE_STRING(str_ram_maam, 6, "M'AAM");                                               /* 4D76 */
SPACE_STRING(str_ram_sir, 4, "SIR");                                                  /* 4D7C */
SPACE_STRING(str_no_rigging_to_shear, 40, "THEY HAVEN'T ANY RIGGING LEFT TO SHEAR!"); /* 4D80 */
SPACE_STRING(str_attempting_shear, 33, "ATTEMPTING A SHEAR ATTACK CAP'N!");           /* 4DA8 */
SPACE_STRING(str_shear_too_far, 41, "THE ENEMY SHIP IS TOO FAR AWAY TO SHEAR.");      /* 4DC9 */
SPACE_STRING(str_shear_too_close, 38, "THE ENEMY SHIP IS TOO CLOSE TO SHEAR.");       /* 4DF2 */

// [DR-1.0.1 #235] The combat panel's twelve ids and the travel panel's six (CP_235 F-1, F-7).
enum {
    COMBAT_FIRE = 0x14,
    COMBAT_RAM = 0x15,
    COMBAT_SHEAR = 0x16,
    COMBAT_SPELLJAM = 0x17,
    COMBAT_FASTER = 0x18,
    COMBAT_STOP = 0x19,
    COMBAT_WEAPONS = 0x1A,
    COMBAT_GRAPPLE = 0x1B,
    COMBAT_HAIL = 0x1C,
    COMBAT_LEFT = 0x1D,
    COMBAT_SLOWER = 0x1E,
    COMBAT_RIGHT = 0x1F
};

enum {
    NSPACE_SPELLJAM = 0x14,
    NSPACE_FASTER = 0x15,
    NSPACE_STOP = 0x16,
    NSPACE_LEFT = 0x17,
    NSPACE_SLOWER = 0x18,
    NSPACE_RIGHT = 0x19
};

// [DR-1.0.1 #235] RAM and SHEAR (CP_235 F-2-F-6): the tonnage's scale 10 and the ram type that
// rams any size (3); the reach's cells (labs below 2) and the distances (626-2999); the rigging
// limit 1; the orders 1 (ram) and 2 (shear); the aim's base 10, its d20 and its roll of 1024; the
// lines' colour 14h; the draws' divisor 8000h. The rumour pick (F-8): the d100, the sequential
// band below 10 (the wrap at 10), the random 70 from 10.
enum {
    RAM_SCALE = 10,
    RAM_ANY_SIZE = 3,
    REACH_CELLS = 2,
    REACH_CLOSE = 625,
    REACH_FAR = 3000,
    RIGGING_LEFT = 1,
    ORDER_RAM = 1,
    ORDER_SHEAR = 2,
    AIM_BASE = 10,
    AIM_D20 = 20,
    AIM_ROLLS = 1024,
    POSITION_HELM = 2,
    PRESS_COLOR = 0x14,
    RAND_RANGE = 0x8000,
    RUMOR_D100 = 100,
    RUMOR_SEQUENTIAL = 10,
    RUMOR_ROLLS = 70,
    RUMOR_FIRST = 10
};

// [DR-1.0.1 #235] A roll of 0 to k - 1 from a draw: r x k / 8000h, C's truncating division as
// LDIV@'s (CP_235 D-1).
static int16_t panel_scale(int16_t r, int32_t k) { return (int16_t)((int32_t)r * k / RAND_RANGE); }

// [DR-1.0.1 #235] Every draw is written in its function's own body, so that a trace build's
// rand.tsv names it (TA-1.0.1.1 §4.6: the caller's __func__; brand.h; as sf3_combat.c's
// COMBAT_ROLL).
#define PANEL_ROLL(rng, k) panel_scale(brand_rand(rng), (k))

// [DR-1.0.1 #235] CP_235 F-3: within the neighbour cells: Borland's labs of the 32-bit wrapped
// difference below 2, where labs(-2^31) stays negative and passes (as sf3_move.c's move_near; C's
// labs(LONG_MIN) is undefined).
static bool panel_near(int32_t a, int32_t b)
{
    int32_t diff = panel_s32((uint32_t)a - (uint32_t)b);
    return diff == INT32_MIN || (diff > -REACH_CELLS && diff < REACH_CELLS);
}

// [DR-1.0.1 #235] CP_235 F-3: the reach gate of RAM and SHEAR: the enemy's sys_x and sys_y equal to
// ours as 32-bit words, its cells within one of ours on each axis.
static bool panel_in_reach(const WorldDgroup *d)
{
    const SPACE_POS *a = &d->ship_obj.pos;
    const SPACE_POS *b = &d->enemy_obj.pos;
    return b->sys_x == a->sys_x && b->sys_y == a->sys_y && panel_near(b->cell_x, a->cell_x) &&
           panel_near(b->cell_y, a->cell_y);
}

// [DR-1.0.1 #235] CP_235 F-4: the distance: isqrt_long of the 32-bit wrapped sum of LXMUL's squares
// of the enemy less our ship in space_pos_common_frame's frame, as a signed long (at most 65535:
// the original's negative branches are dead; sf3_combat.c's combat_dist rule).
static int32_t panel_dist(WorldDgroup *d)
{
    int32_t ax = 0;
    int32_t ay = 0;
    int32_t bx = 0;
    int32_t by = 0;
    space_pos_common_frame(&d->ship_obj.pos, &d->enemy_obj.pos, &ax, &ay, &bx, &by);
    uint32_t dx = (uint32_t)bx - (uint32_t)ax;
    uint32_t dy = (uint32_t)by - (uint32_t)ay;
    return panel_s32(isqrt_long(dx * dx + dy * dy));
}

// [DR-1.0.1 #235] CP_235 F-4: a distance RAM and SHEAR accept: 625 < d < 3000 (signed).
static bool panel_in_range(int32_t dist) { return dist > REACH_CLOSE && dist < REACH_FAR; }

// [DR-1.0.1 #235] CP_235 F-4: a refused distance's line in 14h: at most 625 too close, else too
// far.
static void panel_range_line(int32_t dist, const char *close, const char *far)
{
    textwin_print((char *)(dist <= REACH_CLOSE ? close : far), PRESS_COLOR);
}

// [DR-1.0.1 #235] CP_235 F-2: RAM's size test: the enemy's tonnage x 10 cut to its low 16 bits
// (imul, then cwd), divided signed by ours; a quotient of 0 is too small. TA-1.0.1.8 AD-17 (b): our
// tonnage 0 is FATAL_PORT "combat_button_press" before the division (every SHIPS.SHI record weighs
// 10-200; a zeroed ship has ram_type 0, refused first). -8000h / -1, which the original's idiv
// faulted on and no input forms, gives 8000h here: not 0, the same branch.
static bool panel_too_small(const SF3_GAME *g)
{
    int16_t product = panel_s16((uint16_t)((uint32_t)(uint16_t)g->enemy.tonnage * RAM_SCALE));
    if (g->ship.tonnage == 0) {
        proc_fatal(FATAL_PORT, 0, "combat_button_press");
    }
    return (int32_t)product / (int32_t)g->ship.tonnage == 0;
}

// [DR-1.0.1 #235] CP_235 F-2: RAM's refusals in order, each line in 14h: no ram (ram_type 0) "BUT,
// <SIR or M'AAM by the captain's gender byte, M'AAM when not 0>. THIS SHIP DOESN'T HAVE A RAM.";
// then, but for ram_type 3, the size test's "ENEMY SHIP TOO SMALL TO RAM.". True when RAM goes on.
static bool panel_ram_fitted(const SF3_GAME *g)
{
    if (g->ship.ram_type == 0) {
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_no_ram_fmt,
                 g_party.crew[0].gender != 0 ? str_ram_maam : str_ram_sir);
        textwin_print(g_sprintf_buf, PRESS_COLOR);
        return false;
    }
    if (g->ship.ram_type != RAM_ANY_SIZE && panel_too_small(g)) {
        textwin_print((char *)str_ram_too_small, PRESS_COLOR);
        return false;
    }
    return true;
}

// [DR-1.0.1 #235] TA-1.0.1.8 §4.6, §12 seam 3 (CP_235 F-1-F-6, F-9): a pressed combat button on
// g_world, g_party and g_rand. The id as an unsigned span from 14h (12 ids): 14h fire_weapons; 15h
// RAM; 16h SHEAR; 17h spelljam_start; 18h helm_faster; 19h spelljam_set_mode(0) and the autopilot
// off; 1Ah weapons_select_dialog; 1Bh grapple_enemy; 1Ch parley_run; 1Dh helm_turn_left; 1Eh
// helm_slower; 1Fh helm_turn_right; any other id nothing. RAM, SHEAR, 1Bh and 1Ch first set
// enemy_tactic_time to the frame count (32-bit); 14h-17h and 1Ah-1Ch end with gui_event_pending 0,
// the others keep it. RAM: its refusals (panel_ram_fitted), then the reach gate (silent when
// failing), then the distance: accepted ram_order 1, "ATTEMPTING TO RAM CAP'N!", then the aim (GD
// §13, kept): n = position_thac0[2] - (10 - the enemy's gunnery), both bytes unsigned, 16-bit
// signed; a d20 above n draws again and ram_aim_offset is the low byte of that draw x 1024 / 8000h,
// else 0. SHEAR: rigging_hits_dealt above 1 "THEY HAVEN'T ANY RIGGING LEFT TO SHEAR!"; else the
// gate and the distance, accepted ram_order 2 and "ATTEMPTING A SHEAR ATTACK CAP'N!" (no size test,
// no draw, the aim kept). Refused distances: "THE ENEMY SHIP IS TOO CLOSE TO RAM." (or SHEAR.) at
// most 625, else "...TOO FAR AWAY TO RAM." (SHEAR.). Every path ends with the dispatcher's reset of
// g_screen_buttons. Lines in 14h through C3's text window: no image of its own (TA-1.0.1.8 AD-18).
// AD-17 (b): our tonnage 0 at RAM's size test is FATAL_PORT (panel_too_small); no other access
// needs a guard. Draws: RAM's accepted aim, 1 or 2; the callees' own.
// Original: SF3 combat_button_press (OVL37:04C0)
void combat_button_press(int16_t id)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &g_world.dgroup;
    SF3_GAME *g = &g_world.game;
    switch (id) {
    case COMBAT_FIRE:
        fire_weapons();
        d->gui_event_pending = 0;
        break;
    case COMBAT_RAM:
        g->enemy_tactic_time = panel_s32(d->frame_count);
        if (panel_ram_fitted(g) && panel_in_reach(d)) {
            int32_t dist = panel_dist(d);
            if (panel_in_range(dist)) {
                g->ram_order = ORDER_RAM;
                textwin_print((char *)str_attempting_ram, PRESS_COLOR);
                int16_t n = (int16_t)(g_party.position_thac0[POSITION_HELM] -
                                      (AIM_BASE - g->enemy.gunnery));
                if (n < PANEL_ROLL(&g_rand, AIM_D20)) {
                    g->ram_aim_offset = (uint8_t)((uint16_t)PANEL_ROLL(&g_rand, AIM_ROLLS) & 0xFFu);
                } else {
                    g->ram_aim_offset = 0;
                }
            } else {
                panel_range_line(dist, str_ram_too_close, str_ram_too_far);
            }
        }
        d->gui_event_pending = 0;
        break;
    case COMBAT_SHEAR:
        g->enemy_tactic_time = panel_s32(d->frame_count);
        if (g->rigging_hits_dealt > RIGGING_LEFT) {
            textwin_print((char *)str_no_rigging_to_shear, PRESS_COLOR);
        } else if (panel_in_reach(d)) {
            int32_t dist = panel_dist(d);
            if (panel_in_range(dist)) {
                g->ram_order = ORDER_SHEAR;
                textwin_print((char *)str_attempting_shear, PRESS_COLOR);
            } else {
                panel_range_line(dist, str_shear_too_close, str_shear_too_far);
            }
        }
        d->gui_event_pending = 0;
        break;
    case COMBAT_SPELLJAM:
        spelljam_start();
        d->gui_event_pending = 0;
        break;
    case COMBAT_FASTER:
        helm_faster(&g_world, &g_party, &g_rand);
        break;
    case COMBAT_STOP:
        spelljam_set_mode(0);
        d->autopilot = 0;
        break;
    case COMBAT_WEAPONS:
        weapons_select_dialog();
        d->gui_event_pending = 0;
        break;
    case COMBAT_GRAPPLE:
        g->enemy_tactic_time = panel_s32(d->frame_count);
        grapple_enemy();
        d->gui_event_pending = 0;
        break;
    case COMBAT_HAIL:
        g->enemy_tactic_time = panel_s32(d->frame_count);
        parley_run();
        d->gui_event_pending = 0;
        break;
    case COMBAT_LEFT:
        helm_turn_left();
        break;
    case COMBAT_SLOWER:
        helm_slower();
        break;
    case COMBAT_RIGHT:
        helm_turn_right();
        break;
    default:
        break;
    }
    (void)gui_dispatch(g_screen_buttons, NULL, NULL, -1);
}

// [DR-1.0.1 #235] TA-1.0.1.8 §4.6, §12 seam 3 (CP_235 F-7): a pressed travel-panel button on
// g_world, g_party and g_rand. The id as an unsigned span from 14h (6 ids): 14h spelljam_start, 15h
// helm_faster, 16h spelljam_set_mode(0) and the autopilot off, 17h helm_turn_left, 18h helm_slower,
// 19h helm_turn_right; any other id nothing. No enemy_tactic_time and no gui_event_pending write;
// every path ends with the dispatcher's reset of g_screen_buttons. No draw of its own.
// Original: SF3 nspace_button_press (OVL37:099C)
void nspace_button_press(int16_t id)
{
    SJ_TRACE_FN();
    switch (id) {
    case NSPACE_SPELLJAM:
        spelljam_start();
        break;
    case NSPACE_FASTER:
        helm_faster(&g_world, &g_party, &g_rand);
        break;
    case NSPACE_STOP:
        spelljam_set_mode(0);
        g_world.dgroup.autopilot = 0;
        break;
    case NSPACE_LEFT:
        helm_turn_left();
        break;
    case NSPACE_SLOWER:
        helm_slower();
        break;
    case NSPACE_RIGHT:
        helm_turn_right();
        break;
    default:
        break;
    }
    (void)gui_dispatch(g_screen_buttons, NULL, NULL, -1);
}

// [DR-1.0.1 #235] TA-1.0.1.8 §4.4's rule function (AD-4; CP_235 F-8): the rumour's record from w
// and rng. A d100 (r x 100 / 8000h) below 10 (signed) gives w's rumor_next (the byte
// zero-extended), which then counts on by 1 (8-bit) and wraps to 0 only at 10; else a second draw
// gives 10 + r x 70 / 8000h (10-79). Writes only rumor_next; 1 or 2 draws. Every shipped save holds
// rumor_next 0 and only this function writes it, so it stays 0-9; a byte of 10 or more is returned
// and counts on to FFh, then 0 (kept). Original: SF3 rumor_pick_index (OVL37:0000)
int16_t rumor_pick_index(World *w, BorlandRand *rng)
{
    SJ_TRACE_FN();
    if (PANEL_ROLL(rng, RUMOR_D100) < RUMOR_SEQUENTIAL) {
        SF3_GAME *g = &w->game;
        int16_t v = g->rumor_next;
        g->rumor_next = (uint8_t)(g->rumor_next + 1u);
        if (g->rumor_next == RUMOR_SEQUENTIAL) {
            g->rumor_next = 0;
        }
        return v;
    }
    return (int16_t)(PANEL_ROLL(rng, RUMOR_ROLLS) + RUMOR_FIRST);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
