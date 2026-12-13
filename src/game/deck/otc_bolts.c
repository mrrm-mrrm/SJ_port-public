// [DR-1.0.1 #316] [DR-1.0.1 #320] game/deck's OVL19, OVL22 and OVL23 (TA-1.0.1.10 §4.1, §4.2,
// §4.8, AD-11, AD-12, AD-13, AD-19, AD-22; GD-1.0.1 RL-1, RL-6, PD-15, PD-90, PD-91, §13; coding
// plan CP_316 C-4, C-5, C-7, C-8, D-1, D-8 to D-11; #320: the projectile's and the lightning's
// waits end at the wrap, coding plan CP_320 D-9): the projectiles, LIGHTNING BOLT, the explosions
// and CONE OF COLD, projectile_anim_play, lightning_segment_draw, lightning_bounce, lightning_bolt,
// explosion_draw, explosion_anim_play, cone_trail_draw and cone_of_cold (SJ_decomp src/otc/OVL19.c,
// OVL22.c, OVL23.c; docs/game/otc-spells.md "Projectiles", "LIGHTNING BOLT", "Explosions", "CONE OF
// COLD", "Quirks (P5.68)", "Quirks (P5.69)"), as the original in its offset order, with the strings
// they read. They draw into OTC's buffer, which keeps no save-under (AD-13's #306 line), and open
// no box, list, input box or paged text.
#include "game/deck/deck.h"
#include "deck_internal.h"

#include "audio/audio.h"
#include "engine/draw/draw.h"
#include "engine/gui/gui.h"
#include "engine/input/input.h"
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
#include <string.h>

// memset is bounded here; the analyzer asks for Annex K's _s forms, which are not portable C
// (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// The original's constants (CP_316 C-4, C-5, D-1): the cell and view geometry, the cell flags, the
// projectile kinds and their SPELLANM entries, the colours, the sounds, the pauses, the stepper's
// speeds, the lightning's and the cone's lists, the explosion's angles, the MSH fields and the
// error codes.
enum {
    CELL_PX = 24,
    CELL_HALF = 12,
    VIEW_X0 = 8,
    VIEW_Y0 = 7,
    VIEW_X_MAX = 0xAF,
    VIEW_Y_MAX = 0x96,
    SCROLL_CELLS = 3,
    SCROLL_PX = 0x48,
    CELL_STAIRS = 0x08,
    KIND_HIT = 0x00,
    KIND_BURST = 0x01,
    KIND_PLAIN = 0x02,
    KIND_BLANK_3 = 0x03,
    KIND_BLANK_4 = 0x04,
    KIND_LOOP_FIRST = 0x05,
    KIND_LOOP_LAST = 0x0A,
    KIND_PLAIN_ICE = 0x0B,
    KIND_HIT_ANIM = 0x0C,
    KIND_MISS = 0x0D,
    KIND_END = 0x0E,
    ANIM_KINDS = 12,
    ANIM_DELAY = 5,
    ANIM_FRAMES = 5,
    ANIM_LOOP_FRAMES = 6,
    ANIM_LOOP_ENTRY_LESS = 2,
    ANIM_ICE_ENTRY = 8,
    ANIM_HIT_DELAY = 1,
    ANIM_HIT_FRAMES = 8,
    ANIM_HIT_ENTRY = 9,
    SPLASH_DELAY = 3,
    SPLASH_ENTRY = 3,
    BURST_ENTRY = 2,
    SPLASH_DX = 5,
    SPLASH_DY = -8,
    MISS_STEPS = 24,
    FLIGHT_SPEED = 8,
    STROKE_COLOR = 0x60,
    STROKE_SHADOW = 0x5F,
    SHADOW_DX = -5,
    SHADOW_DY = 6,
    HIT_SOUND = 0x1E,
    HIT_SOUNDS = 4,
    SOUND_VOLUME = 6000,
    SOUND_PAN = 6001,
    PAUSE_FRAMES = 0x28,
    PAUSE_MISS = 0x32,
    LIGHTNING_TICKS = 0x96,
    LIGHTNING_STROKES = 4,
    LIGHTNING_STEP = 8,
    LIGHTNING_NEAR = 8,
    LIGHTNING_COLOR = 0x94,
    LIGHTNING_COLORS = 12,
    LIGHTNING_CELLS = 9,
    LIGHTNING_LIST = 20,
    LIGHTNING_SEGMENTS = 16,
    LIGHTNING_MARGIN = 2,
    BOUNCE_REACH = 0x20,
    NEIGHBOURS = 4,
    ANGLES = 0x400,
    ANGLE_STEP_MIN = 10,
    RING_COPIES = 7,
    JITTER = 3,
    COIN = 100,
    COIN_HALF = 50,
    BLAST_X = 20,
    BLAST_Y = 19,
    BLAST_STEP_DIV = 5,
    CONE_LIST = 90,
    CONE_NEAR = 8,
    CONE_PAUSE = 4,
    CONE_EDGE = 2,
    CONE_LAST_TICK = 0xFFFF,
    MSH_W = 4,
    MSH_H = 6,
    ERROR_CONE_LIST = 0x6F,
    ERROR_CONE_IMAGE = 0x73
};

// cone_of_cold's states (the original's char local_2b): before the first tick, flying, stopped,
// the closing pause ('2').
enum { CONE_START = -1, CONE_FLYING = 0, CONE_STOPPED = 1, CONE_PAUSE_STATE = 0x32 };

// cone_of_cold's damage: category 4, kind 5 (cold), no flags, spell level 5; lightning_bolt's:
// category 1 (GD-1.0.1 PD-90), kind 1, no flags, spell level 3.
enum {
    CONE_CATEGORY = 4,
    CONE_KIND = 5,
    CONE_SPELL_LEVEL = 5,
    BOLT_CATEGORY = 1,
    BOLT_KIND = 1,
    BOLT_SPELL_LEVEL = 3
};

// OTC DGROUP 201C, 2024 (CP_316 D-1): cone_of_cold's list block and image.
static const char str_cone_lgt_dmg[] = "lgt dmg"; /* 201C */
static const char str_cone_icestrm[] = "icestrm"; /* 2024 */

// ------------------------------------------------------------------------------ the helpers

// A sum or product as the original's 16-bit register keeps it.
static int16_t bolt_s16(int32_t v)
{
    uint16_t u = (uint16_t)((uint32_t)v & 0xFFFFu);
    return u < 0x8000u ? (int16_t)u : (int16_t)((int32_t)u - 0x10000);
}

// The original's 16-bit absolute value (xor with the sign, minus the sign): -32768 stays.
static int16_t bolt_abs16(int16_t v) { return v < 0 ? bolt_s16(-(int32_t)v) : v; }

// A draw of g_rand x sides / 8000h, the original's rand() * n / 8000h (CP_316 D-8).
static int16_t bolt_rand(int16_t sides)
{
    return (int16_t)((int32_t)brand_rand(&g_rand) * sides / 0x8000);
}

static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }

// The floor of v / 4096 for either sign: the original's arithmetic shift right by 12 (CP_316
// D-10; otc_actions.c's act_floor12).
static int32_t fl12(int32_t v) { return v >= 0 ? v / 4096 : -((-v + 4095) / 4096); }

// TA-1.0.1.10 AD-12 (b) (CP_316 C-7): the map's width as the original divides by it; 0 is
// proc_fatal(FATAL_PORT, 0, fn) before the first division (every shipped level is at least 24
// wide).
static int16_t bolt_width(const char *fn)
{
    int16_t w = (int16_t)g_otc.map->h.width;
    if (w == 0) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    return w;
}

// The opaque test of cell (x, y) through the accessor (TA-1.0.1.10 §4.4; AD-12 (c)), the index in
// 32 bits; the flags through *flags when not NULL.
static bool bolt_opaque(int32_t x, int32_t y, uint8_t *flags, const char *fn)
{
    uint8_t f = deck_oml_cell(g_otc.map, x + y * (int32_t)g_otc.map->h.width, fn)->flags;
    if (flags != NULL) {
        *flags = f;
    }
    return oml_flags_opaque(f) != 0;
}

// A SPELLANM block's frame at the 16-bit offset, frame 0's size word first and each frame that
// size + 2 apart (CP_316 C-4, D-8; otc_map.c's spellanm_frame).
static uint8_t *bolt_frame(uint8_t *block, int8_t frame)
{
    uint16_t step = (uint16_t)(le16(block) + 2);
    return block + (uint16_t)(step * frame + 2);
}

// The wait for a timer tick of OTC's loops (otc_target.c's).
static void bolt_tick(void)
{
    do {
        game_poll();
    } while (g_timer_ticked == 0);
}

// The map, its dressings and danims and the figures in the view, as each animation redraws them.
static void bolt_redraw(void)
{
    map_draw_tiles(g_otc.map, (uint8_t *)g_otc.tile_lib, g_otc.view_cell);
    map_draw_dressings(g_otc.map, (uint8_t *)g_otc.dress_lib, g_otc.view_cell);
    map_draw_danims(g_otc.map, (uint8_t *)g_otc.tnm_lib, g_otc.view_cell);
    figures_draw((uint8_t *)g_otc.icon_lib, g_otc.view_cell);
}

// A frame's end: the cursor, the view marked dirty, the buffer presented.
static void bolt_present(void)
{
    mouse_cursor_draw();
    drawbuf_mark_dirty(&g_otc.view_rect);
    drawbuf_present();
}

// The flight's point in the view and its cell (CP_316 C-4, the projectile's and the cone's): the
// point (x, y) less the kept view vc0's corner, + 12 and the scroll so far; target_x and target_y
// the current view's column and row + the quotient by 24 (C's truncation, the original's idiv);
// then *px + 8 and *py + 7.
static void bolt_point_cell(int16_t w, int16_t vc0, int16_t x, int16_t y, int16_t scroll_x,
                            int16_t scroll_y, int16_t *px, int16_t *py)
{
    int16_t col = (int16_t)(vc0 % w);
    int16_t row = (int16_t)(vc0 / w);
    *px = bolt_s16((int32_t)x - (int32_t)col * CELL_PX + CELL_HALF + scroll_x);
    *py = bolt_s16((int32_t)y - (int32_t)row * CELL_PX + CELL_HALF + scroll_y);
    g_otc.target_x = bolt_s16((int32_t)(g_otc.view_cell % w) + *px / CELL_PX);
    g_otc.target_y = bolt_s16((int32_t)(g_otc.view_cell / w) + *py / CELL_PX);
}

// The view's scroll by 3 cells when the point leaves (8, 7)-(175, 150) (CP_316 C-4): left or up
// the scroll + 72, the target and the view cell - 3 (- 3 rows); right or down the reverse. So on a
// scroll tick the visibility centre lies 2 cells beyond the point (left, up) or 3 (right, down):
// otc-spells.md P5.69 "misplaced", kept (GD-1.0.1 RL-1).
static void bolt_scroll(int16_t w, int16_t px, int16_t py, int16_t *scroll_x, int16_t *scroll_y)
{
    if (px < VIEW_X0) {
        *scroll_x = bolt_s16((int32_t)*scroll_x + SCROLL_PX);
        g_otc.target_x = bolt_s16((int32_t)g_otc.target_x - SCROLL_CELLS);
        g_otc.view_cell = bolt_s16((int32_t)g_otc.view_cell - SCROLL_CELLS);
    } else if (px > VIEW_X_MAX) {
        *scroll_x = bolt_s16((int32_t)*scroll_x - SCROLL_PX);
        g_otc.target_x = bolt_s16((int32_t)g_otc.target_x + SCROLL_CELLS);
        g_otc.view_cell = bolt_s16((int32_t)g_otc.view_cell + SCROLL_CELLS);
    }
    if (py < VIEW_Y0) {
        *scroll_y = bolt_s16((int32_t)*scroll_y + SCROLL_PX);
        g_otc.target_y = bolt_s16((int32_t)g_otc.target_y - SCROLL_CELLS);
        g_otc.view_cell = bolt_s16((int32_t)g_otc.view_cell - (int32_t)w * SCROLL_CELLS);
    } else if (py > VIEW_Y_MAX) {
        *scroll_y = bolt_s16((int32_t)*scroll_y - SCROLL_PX);
        g_otc.target_y = bolt_s16((int32_t)g_otc.target_y + SCROLL_CELLS);
        g_otc.view_cell = bolt_s16((int32_t)g_otc.view_cell + (int32_t)w * SCROLL_CELLS);
    }
}

// A stroke from (x1, y1) to (x2, y2) clipped to the view (clip_line_rect writing back into the
// four), drawn when a part is visible.
static void bolt_stroke(int16_t *x1, int16_t *y1, int16_t *x2, int16_t *y2)
{
    if (clip_line_rect(x1, y1, x2, y2, &g_otc.view_rect) != 0) {
        gfx_line(*x1, *y1, *x2, *y2);
    }
}

// projectile_anim_play's SPELLANM entry and frame count by kind (CP_316 C-4's table): kind - 1
// (unsigned) below 12; 3 and 4 set nothing.
static void bolt_anim_kind(uint16_t kind)
{
    uint16_t k = (uint16_t)(kind - 1);
    if (k >= ANIM_KINDS) {
        return;
    }
    OML_DANIM *a = &g_otc.spell_anim;
    switch (kind) {
    case KIND_BURST:
        a->frame_count = ANIM_FRAMES;
        a->entry = 1;
        break;
    case KIND_PLAIN:
    case KIND_LOOP_FIRST:
    case KIND_LOOP_LAST:
        a->frame_count = ANIM_FRAMES;
        a->entry = 0;
        break;
    case KIND_BLANK_3:
    case KIND_BLANK_4:
        break;
    case KIND_PLAIN_ICE:
        a->frame_count = ANIM_FRAMES;
        a->entry = ANIM_ICE_ENTRY;
        break;
    case KIND_HIT_ANIM:
        a->delay = ANIM_HIT_DELAY;
        a->frame_count = ANIM_HIT_FRAMES;
        a->entry = ANIM_HIT_ENTRY;
        break;
    default:
        a->frame_count = ANIM_LOOP_FRAMES;
        a->entry = (uint8_t)(kind - ANIM_LOOP_ENTRY_LESS);
        break;
    }
}

// A new animation in g_otc.spell_anim: delay, frame_count frames from 0, entry, mode 0.
static void bolt_anim_set(uint8_t delay, uint8_t entry)
{
    g_otc.spell_anim.delay = delay;
    g_otc.spell_anim.frame_count = ANIM_FRAMES;
    g_otc.spell_anim.frame = 0;
    g_otc.spell_anim.entry = entry;
    g_otc.spell_anim.mode = 0;
}

// [DR-1.0.1 #320] The projectile's pause over (coding plan CP_320 D-9): pause_until reached by the
// counter, the original's test, or, for an end that did not wrap, the counter below the pause's
// start, which it first is at its wrap.
static bool bolt_pause_over(uint16_t start)
{
    // GD-1.0.1 PD-15 (AD-22)
    return g_otc.pause_until <= g_timer_ticks ||
           (g_otc.pause_until >= start && g_timer_ticks < start);
}

// ------------------------------------------------------------------------------ OVL19

// [DR-1.0.1 #316] [DR-1.0.1 #320] A projectile from cell (x1, y1) to cell (x2, y2) and its effect
// (CP_316 C-4, D-8). The view saved, target_mode 1 on (x1, y1), centred; a LINE_STEP from the
// cells' corners (x 24) at speed 8; kind 0Dh (a miss) moves only the argument end 24 unbounded
// steps on, so the flight still ends on its target, the extension changing only the error term
// (OVL19:00A5-00F4); the anim's delay 5, mode, frame and entry 0, then C-4's table; the block of
// its entry. Each timer tick: state 0 steps the line (not when the start is the argument end) and a
// failed step is the arrival (state 1); still in flight, the point's cell is the visibility centre
// and the view scrolls at its edge (P5.69, kept). The cursor erased, input_get, the map redrawn. In
// flight kinds 0 and 0Dh draw an 8-pixel stroke along dir (60h) and its shadow 5 left and 6 down
// (5Fh), each clipped into the point; kinds 1, 2, 5-0Ch the anim's frame centred. The arrival:
// kinds 0 and 0Ch one rand(4) draw, sound 1Eh + it with PREFS.sound only, kind 0's point + (5, -8),
// the splash (entry 3, delay 3) less its frame 0's half size, not re-centred on the target (P5.69,
// kept); kind 1 re-centred on the burst (entry 2); kinds 5-0Ah and 0Dh the frame loop; any other
// kind ends. Then kinds 2-4 and 0Bh nothing; 0Dh 50 ticks of g_combat_pause_until; the others the
// frame drawn until the last frame, then 40 ticks; the pauses 16-bit against g_timer_ticks; an
// end that did not wrap also ends once the counter is below the pause's start, at its wrap
// (GD-1.0.1 PD-15, TA-1.0.1.10 AD-22: bolt_pause_over), an end that wraps keeps the original's
// test (GD-1.0.1 RL-6). An unmoving start is the arrival after its first tick. The view restored
// (not redrawn), target_mode 0, the block freed; target_x, target_y and pause_until stay as left.
// A map of width 0 is proc_fatal(FATAL_PORT, 0, "projectile_anim_play") at entry (AD-12 (b)).
// Returns 1. Original: OTC projectile_anim_play (OVL19:0000)
int16_t projectile_anim_play(int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint16_t kind)
{
    SJ_TRACE_FN();
    int16_t w = bolt_width("projectile_anim_play");
    uint8_t state = 0;
    int16_t save_cell = g_otc.view_cell;
    int16_t save_row = g_otc.view_row;
    int16_t save_col = g_otc.view_col;
    g_otc.target_mode = 1;
    g_otc.target_x = x1;
    g_otc.target_y = y1;
    combat_view_center(x1, y1);
    int16_t sx = bolt_s16((int32_t)x1 * CELL_PX);
    int16_t sy = bolt_s16((int32_t)y1 * CELL_PX);
    int16_t ex = bolt_s16((int32_t)x2 * CELL_PX);
    int16_t ey = bolt_s16((int32_t)y2 * CELL_PX);
    int16_t vc0 = g_otc.view_cell;
    LINE_STEP line;
    memset(&line, 0, sizeof line);
    line.speed = FLIGHT_SPEED;
    line.x1 = sx;
    line.y1 = sy;
    line.x2 = ex;
    line.y2 = ey;
    line_step_init(&line);
    int16_t speed = line.speed;
    if (kind == KIND_MISS) {
        line.speed = 1;
        line.x = ex;
        line.y = ey;
        for (int16_t i = 0; i < MISS_STEPS; i++) {
            line_step_unbounded(&line);
        }
        ex = line.x;
        ey = line.y;
        line.x = sx;
        line.y = sy;
    }
    int16_t scroll_y = 0;
    int16_t scroll_x = 0;
    g_otc.spell_anim.delay = ANIM_DELAY;
    g_otc.spell_anim.mode = 0;
    g_otc.spell_anim.frame = 0;
    g_otc.spell_anim.entry = 0;
    bolt_anim_kind(kind);
    line.speed = speed;
    uint8_t *block = spellanm_load((int16_t)g_otc.spell_anim.entry);
    bool moving = !(sx == ex && sy == ey);
    int16_t px = 0;
    int16_t py = 0;
    uint8_t *shown = bolt_frame(block, 0);
    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    bool done = false;
    uint16_t pause_start = 0;
    while (!done) {
        bolt_tick();
        if (state == 0) {
            if (moving && line_step(&line) != 0) {
                state = (uint8_t)(state + 1);
            }
            if (state == 0) {
                bolt_point_cell(w, vc0, line.x, line.y, scroll_x, scroll_y, &px, &py);
                px = bolt_s16((int32_t)px + VIEW_X0);
                py = bolt_s16((int32_t)py + VIEW_Y0);
                bolt_scroll(w, px, py, &scroll_x, &scroll_y);
            }
        }
        mouse_cursor_erase();
        (void)input_get(&ev);
        bolt_redraw();
        if (state == 0) {
            switch (kind) {
            case KIND_HIT:
            case KIND_MISS: {
                gfx_set_color(STROKE_COLOR);
                int16_t tx = bolt_s16((int32_t)px + line.dir_x);
                int16_t ty = bolt_s16((int32_t)py + line.dir_y);
                bolt_stroke(&px, &py, &tx, &ty);
                gfx_set_color(STROKE_SHADOW);
                px = bolt_s16((int32_t)px + SHADOW_DX);
                py = bolt_s16((int32_t)py + SHADOW_DY);
                tx = bolt_s16((int32_t)tx + SHADOW_DX);
                ty = bolt_s16((int32_t)ty + SHADOW_DY);
                bolt_stroke(&px, &py, &tx, &ty);
                break;
            }
            case KIND_BURST:
            case KIND_PLAIN:
            case KIND_LOOP_FIRST:
            case KIND_LOOP_FIRST + 1:
            case KIND_LOOP_FIRST + 2:
            case KIND_LOOP_FIRST + 3:
            case KIND_LOOP_FIRST + 4:
            case KIND_LOOP_LAST:
            case KIND_PLAIN_ICE:
            case KIND_HIT_ANIM:
                shown = bolt_frame(block, g_otc.spell_anim.frame);
                g_drawbuf_erase_enabled = 0;
                px = bolt_s16((int32_t)px - (le16(shown + MSH_W) >> 1));
                py = bolt_s16((int32_t)py - (le16(shown + MSH_H) >> 1));
                (void)msh_draw_clip_rect_nodirty(shown, px, py, &g_otc.view_rect);
                break;
            default:
                break;
            }
        } else if (state == 1) {
            switch (kind) {
            case KIND_HIT:
            case KIND_HIT_ANIM: {
                mem_free(block, NULL);
                int16_t sound = bolt_s16((int32_t)bolt_rand(HIT_SOUNDS) + HIT_SOUND);
                if (g_prefs.sound != 0) {
                    mel_sound_play((uint8_t)sound, SOUND_VOLUME, SOUND_PAN);
                }
                if (kind == KIND_HIT) {
                    px = bolt_s16((int32_t)px + SPLASH_DX);
                    py = bolt_s16((int32_t)py + SPLASH_DY);
                }
                bolt_anim_set(SPLASH_DELAY, SPLASH_ENTRY);
                block = spellanm_load(SPLASH_ENTRY);
                shown = bolt_frame(block, 0);
                px = bolt_s16((int32_t)px - (le16(shown + MSH_W) >> 1));
                py = bolt_s16((int32_t)py - (le16(shown + MSH_H) >> 1));
                state = (uint8_t)(state + 1);
                break;
            }
            case KIND_BURST:
                px = bolt_s16((int32_t)px + (le16(shown + MSH_W) >> 1));
                py = bolt_s16((int32_t)py + (le16(shown + MSH_H) >> 1));
                mem_free(block, NULL);
                bolt_anim_set(ANIM_DELAY, BURST_ENTRY);
                block = spellanm_load(BURST_ENTRY);
                shown = bolt_frame(block, 0);
                px = bolt_s16((int32_t)px - (le16(shown + MSH_W) >> 1));
                py = bolt_s16((int32_t)py - (le16(shown + MSH_H) >> 1));
                state = (uint8_t)(state + 1);
                break;
            case KIND_LOOP_FIRST:
            case KIND_LOOP_FIRST + 1:
            case KIND_LOOP_FIRST + 2:
            case KIND_LOOP_FIRST + 3:
            case KIND_LOOP_FIRST + 4:
            case KIND_LOOP_LAST:
            case KIND_MISS:
                state = 2;
                break;
            default:
                done = true;
                moving = false;
                break;
            }
        } else if (kind < KIND_END) {
            switch (kind) {
            case KIND_PLAIN:
            case KIND_BLANK_3:
            case KIND_BLANK_4:
            case KIND_PLAIN_ICE:
                break;
            case KIND_MISS:
                if (state == 2) {
                    state = 3;
                } else if (state == 4) {
                    if (bolt_pause_over(pause_start)) {
                        done = true;
                    }
                } else {
                    pause_start = g_timer_ticks;
                    g_otc.pause_until = (uint16_t)(pause_start + PAUSE_MISS);
                    state = (uint8_t)(state + 1);
                }
                break;
            default:
                shown = bolt_frame(block, g_otc.spell_anim.frame);
                g_drawbuf_erase_enabled = 0;
                (void)msh_draw_clip_rect_nodirty(shown, px, py, &g_otc.view_rect);
                if (state == 2) {
                    if ((int16_t)g_otc.spell_anim.frame ==
                        (int16_t)g_otc.spell_anim.frame_count - 1) {
                        state = 3;
                    }
                } else if (state == 4) {
                    if (bolt_pause_over(pause_start)) {
                        done = true;
                    }
                } else {
                    pause_start = g_timer_ticks;
                    g_otc.pause_until = (uint16_t)(pause_start + PAUSE_FRAMES);
                    state = (uint8_t)(state + 1);
                }
                break;
            }
        }
        if (!moving) {
            state = (uint8_t)(state + 1);
            moving = true;
        }
        bolt_present();
    }
    g_otc.view_cell = save_cell;
    g_otc.view_row = save_row;
    g_otc.view_col = save_col;
    g_otc.target_mode = 0;
    mem_free(block, NULL);
    return 1;
}

// [DR-1.0.1 #316] One jagged lightning stroke between the centres of cells (x1, y1) and (x2, y2)
// in the view of view_cell, without the view's origin (8, 7) (P5.69, kept) (CP_316 C-4, D-9): from
// the start, while more than 8 pixels from the end on either axis (16-bit), a step of rand(8) on x
// then y towards the end (away from it when equal), colour 94h + rand(12), the stroke clipped to
// the view and drawn when a part is visible; it goes on from the unclipped point. A map of width 0
// is proc_fatal(FATAL_PORT, 0, "lightning_segment_draw") before the division (AD-12 (b)).
// Original: OTC lightning_segment_draw (OVL19:0855)
void lightning_segment_draw(int16_t x1, int16_t y1, int16_t x2, int16_t y2, int16_t view_cell)
{
    SJ_TRACE_FN();
    int16_t w = bolt_width("lightning_segment_draw");
    int16_t col = (int16_t)(view_cell % w);
    int16_t row = (int16_t)(view_cell / w);
    int16_t ax = bolt_s16(((int32_t)x1 - col) * CELL_PX + CELL_HALF);
    int16_t ex = bolt_s16(((int32_t)x2 - col) * CELL_PX + CELL_HALF);
    int16_t ey = bolt_s16(((int32_t)y2 - row) * CELL_PX + CELL_HALF);
    int16_t ay = bolt_s16(((int32_t)y1 - row) * CELL_PX + CELL_HALF);
    while (bolt_abs16(bolt_s16((int32_t)ex - ax)) > LIGHTNING_NEAR ||
           bolt_abs16(bolt_s16((int32_t)ey - ay)) > LIGHTNING_NEAR) {
        int16_t nx = ax < ex ? bolt_s16((int32_t)ax + bolt_rand(LIGHTNING_STEP))
                             : bolt_s16((int32_t)ax - bolt_rand(LIGHTNING_STEP));
        int16_t ny = ay < ey ? bolt_s16((int32_t)ay + bolt_rand(LIGHTNING_STEP))
                             : bolt_s16((int32_t)ay - bolt_rand(LIGHTNING_STEP));
        gfx_set_color(bolt_s16((int32_t)bolt_rand(LIGHTNING_COLORS) + LIGHTNING_COLOR));
        int16_t cx1 = ax;
        int16_t cy1 = ay;
        int16_t cx2 = nx;
        int16_t cy2 = ny;
        bolt_stroke(&cx1, &cy1, &cx2, &cy2);
        ax = nx;
        ay = ny;
    }
}

// [DR-1.0.1 #316] LIGHTNING BOLT meets the opaque cell (wall_x, wall_y) coming from cell (x, y)
// (CP_316 C-4, D-9): a horizontal line negates dir_x, a vertical one dir_y; else the cell beside
// the wall on the row (wall_x + 1 when dir_x < 1, else wall_x - 1), through the accessor (AD-12
// (c)), decides: opaque negates dir_y, else dir_x. The line then runs from the centre of (x, y) to
// that point + 32 x dir, initialised (speed kept). Original: OTC lightning_bounce (OVL19:0A41)
void lightning_bounce(LINE_STEP *line, int16_t wall_x, int16_t wall_y, int16_t x, int16_t y)
{
    SJ_TRACE_FN();
    if (line->horizontal != 0) {
        line->dir_x = bolt_s16(-(int32_t)line->dir_x);
    } else if (line->vertical != 0) {
        line->dir_y = bolt_s16(-(int32_t)line->dir_y);
    } else {
        int32_t side = line->dir_x < 1 ? (int32_t)wall_x + 1 : (int32_t)wall_x - 1;
        if (bolt_opaque(side, wall_y, NULL, "lightning_bounce")) {
            line->dir_y = bolt_s16(-(int32_t)line->dir_y);
        } else {
            line->dir_x = bolt_s16(-(int32_t)line->dir_x);
        }
    }
    line->x1 = bolt_s16((int32_t)x * CELL_PX + CELL_HALF);
    line->y1 = bolt_s16((int32_t)y * CELL_PX + CELL_HALF);
    line->x2 = bolt_s16((int32_t)line->x1 + (int32_t)line->dir_x * BOUNCE_REACH);
    line->y2 = bolt_s16((int32_t)line->y1 + (int32_t)line->dir_y * BOUNCE_REACH);
    line_step_init(line);
}

// [DR-1.0.1 #316] [DR-1.0.1 #320] LIGHTNING BOLT from cell (x1, y1) at (x2, y2) (CP_316 C-4, D-9).
// At the caster's own cell, a rand(4) neighbour (up, down, left, right), drawn again while it is
// opaque. A line between the cells' centres at speed 1, its point moved to the target; then, while
// fewer than 9 cells are listed and the last cell lies more than 2 inside the map, one unbounded
// pixel step per pass: each new cell that is not opaque, or is stairs (8), is listed (the bolt
// starts at the target and hits any side, some cells twice: P5.69, kept); an opaque one ends a
// segment at the previous cell and bounces the bolt (lightning_bounce). The previous cell ends the
// last segment; a listed cell equal to the next is zeroed once. Each segment: target_mode 1 on its
// start, centred, and while g_timer_ticks is below the 16-bit start + 150 and, for an end that did
// not wrap, not below the start, which it first is at the counter's wrap (GD-1.0.1 PD-15,
// TA-1.0.1.10 AD-22; an end that wraps keeps the original's test: RL-6), the map redrawn with 4
// strokes. The view restored, target_mode 0. Then for each listed cell with x and y nonzero, every
// figure alive on it on g_combat_level takes figure_spell_damage(fig, damage, 1, 1, 0, 3) (GD-1.0.1
// PD-90's category 1). A map of width 0 is proc_fatal(FATAL_PORT, 0, "lightning_bolt") at entry
// (AD-12 (b)), the own cell with four opaque neighbours before its loop (AD-12 (e)), and every cell
// goes through the accessor (AD-12 (c)). The lists stay inside their 20 and 16 entries: at most 9
// cells, and each bounce is followed by a listing (CP_316 C-4). Returns the summed experience
// (32-bit). Original: OTC lightning_bolt (OVL19:0C6E)
int32_t lightning_bolt(int16_t x1, int16_t y1, int16_t x2, int16_t y2, int16_t damage)
{
    SJ_TRACE_FN();
    const char *fn = "lightning_bolt";
    (void)bolt_width(fn);
    if (x1 == x2 && y1 == y2) {
        if (bolt_opaque(x1, (int32_t)y1 - 1, NULL, fn) &&
            bolt_opaque(x1, (int32_t)y1 + 1, NULL, fn) &&
            bolt_opaque((int32_t)x1 - 1, y1, NULL, fn) &&
            bolt_opaque((int32_t)x1 + 1, y1, NULL, fn)) {
            proc_fatal(FATAL_PORT, 0, fn);
        }
        bool again = true;
        while (again) {
            again = false;
            switch (bolt_rand(NEIGHBOURS)) {
            case 0:
                y2 = bolt_s16((int32_t)y1 - 1);
                break;
            case 1:
                y2 = bolt_s16((int32_t)y1 + 1);
                break;
            case 2:
                x2 = bolt_s16((int32_t)x1 - 1);
                break;
            default:
                x2 = bolt_s16((int32_t)x1 + 1);
                break;
            }
            if (bolt_opaque(x2, y2, NULL, fn)) {
                again = true;
                y2 = y1;
                x2 = x1;
            }
        }
    }
    int16_t save_cell = g_otc.view_cell;
    int16_t save_row = g_otc.view_row;
    int16_t save_col = g_otc.view_col;
    LINE_STEP line;
    memset(&line, 0, sizeof line);
    line.x1 = bolt_s16((int32_t)x1 * CELL_PX + CELL_HALF);
    line.y1 = bolt_s16((int32_t)y1 * CELL_PX + CELL_HALF);
    line.x2 = bolt_s16((int32_t)x2 * CELL_PX + CELL_HALF);
    line.y2 = bolt_s16((int32_t)y2 * CELL_PX + CELL_HALF);
    line.speed = 1;
    line_step_init(&line);
    line.x = line.x2;
    line.y = line.y2;
    int16_t list[LIGHTNING_LIST][2];
    int16_t starts[LIGHTNING_SEGMENTS][2];
    int16_t ends[LIGHTNING_SEGMENTS][2];
    memset(list, 0, sizeof list);
    memset(starts, 0, sizeof starts);
    memset(ends, 0, sizeof ends);
    int16_t k = 0;
    int16_t n = 0;
    int16_t prev_y = -1;
    int16_t prev_x = -1;
    starts[0][0] = x2;
    starts[0][1] = y2;
    int16_t c = (int16_t)(bolt_s16((int32_t)line.x2 - CELL_HALF) / CELL_PX);
    int16_t e = (int16_t)(bolt_s16((int32_t)line.y2 - CELL_HALF) / CELL_PX);
    int16_t w_end = (int16_t)(g_otc.map->h.width - LIGHTNING_MARGIN);
    int16_t h_end = (int16_t)(g_otc.map->h.height - LIGHTNING_MARGIN);
    while (n < LIGHTNING_CELLS && LIGHTNING_MARGIN < c && LIGHTNING_MARGIN < e) {
        if (w_end <= c || h_end <= e) {
            break;
        }
        c = (int16_t)(bolt_s16((int32_t)line.x - CELL_HALF) / CELL_PX);
        e = (int16_t)(bolt_s16((int32_t)line.y - CELL_HALF) / CELL_PX);
        if (c != prev_x || e != prev_y) {
            uint8_t flags = 0;
            if (!bolt_opaque(c, e, &flags, fn) || (flags & CELL_STAIRS) != 0) {
                list[n][0] = c;
                list[n][1] = e;
                n = (int16_t)(n + 1);
            } else {
                ends[k][0] = prev_x;
                ends[k][1] = prev_y;
                k = (int16_t)(k + 1);
                starts[k][0] = prev_x;
                starts[k][1] = prev_y;
                lightning_bounce(&line, c, e, prev_x, prev_y);
            }
            prev_x = c;
            prev_y = e;
        }
        line_step_unbounded(&line);
    }
    ends[k][0] = prev_x;
    ends[k][1] = prev_y;
    k = (int16_t)(k + 1);
    for (int16_t i = 0; i < n - 1; i++) {
        if (list[i][0] == list[i + 1][0] && list[i][1] == list[i + 1][1]) {
            list[i][0] = 0;
            list[i][1] = 0;
            i++;
        }
    }
    g_otc.target_mode = 1;
    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    for (int16_t i = 0; i < k; i++) {
        g_otc.target_x = starts[i][0];
        g_otc.target_y = starts[i][1];
        combat_view_center(g_otc.target_x, g_otc.target_y);
        uint16_t start = g_timer_ticks;
        uint16_t end = (uint16_t)(start + LIGHTNING_TICKS);
        // GD-1.0.1 PD-15 (AD-22)
        while (g_timer_ticks < end && !(end >= start && g_timer_ticks < start)) {
            mouse_cursor_erase();
            (void)input_get(&ev);
            bolt_redraw();
            for (int16_t j = 0; j < LIGHTNING_STROKES; j++) {
                lightning_segment_draw(starts[i][0], starts[i][1], ends[i][0], ends[i][1],
                                       g_otc.view_cell);
            }
            bolt_present();
        }
    }
    g_otc.view_cell = save_cell;
    g_otc.view_row = save_row;
    g_otc.view_col = save_col;
    g_otc.target_mode = 0;
    uint32_t xp = 0;
    for (int16_t i = 0; i < n; i++) {
        if (list[i][0] == 0 || list[i][1] == 0) {
            continue;
        }
        for (int16_t j = 0; j < g_otc.figure_count; j++) {
            FIGURE *f = &g_otc.figures[j];
            if (f->alive != 0 && f->pos.x == list[i][0] && f->pos.y == list[i][1] &&
                f->pos.level == g_otc.level) {
                xp += (uint32_t)figure_spell_damage(f, damage, BOLT_CATEGORY, BOLT_KIND, 0,
                                                    BOLT_SPELL_LEVEL);
            }
        }
    }
    return (int32_t)xp;
}

// ------------------------------------------------------------------------------ OVL22

// [DR-1.0.1 #316] An explosion's disk of image copies around the screen point (x, y) (CP_316 C-5,
// D-10): k = radius / spacing, at least 1; for r from radius while r > 0, r - spacing each ring:
// the angle step (uint16) 1024 / (7k) (16-bit product), at least 10; at each angle below 1024
// fix_sin and fix_cos, then on x and on y a jitter of -rand(3) when a rand(100) draw is below 50,
// else +rand(3); the copy at x + floor(r sin / 4096) + jx, y + floor(r cos / 4096) + jy (the
// original's arithmetic shift); then k - 1. Then the image at (x, y). Every copy clipped to the
// view without the dirty mark. spacing below 1, and a ring's k of 0 (radius no multiple of
// spacing), are proc_fatal(FATAL_PORT, 0, "explosion_draw") before the division (AD-12 (b)).
// Original: OTC explosion_draw (OVL22:0000)
void explosion_draw(int16_t x, int16_t y, uint8_t *image, int16_t radius, int16_t spacing)
{
    SJ_TRACE_FN();
    const char *fn = "explosion_draw";
    if (spacing < 1) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    int16_t k = (int16_t)(radius / spacing);
    if (k == 0) {
        k = 1;
    }
    for (int16_t r = radius; r > 0; r = bolt_s16((int32_t)r - spacing)) {
        if (k == 0) {
            proc_fatal(FATAL_PORT, 0, fn);
        }
        uint16_t step = (uint16_t)(ANGLES / (int32_t)bolt_s16((int32_t)k * RING_COPIES));
        if (step < ANGLE_STEP_MIN) {
            step = ANGLE_STEP_MIN;
        }
        for (uint16_t angle = 0; angle < ANGLES; angle = (uint16_t)(angle + step)) {
            int16_t sn = fix_sin((int16_t)angle);
            int16_t cs = fix_cos((int16_t)angle);
            int16_t jx =
                bolt_rand(COIN) < COIN_HALF ? (int16_t)-bolt_rand(JITTER) : bolt_rand(JITTER);
            int16_t jy =
                bolt_rand(COIN) < COIN_HALF ? (int16_t)-bolt_rand(JITTER) : bolt_rand(JITTER);
            (void)msh_draw_clip_rect_nodirty(
                image, bolt_s16((int32_t)x + bolt_s16(fl12((int32_t)r * sn)) + jx),
                bolt_s16((int32_t)y + bolt_s16(fl12((int32_t)r * cs)) + jy), &g_otc.view_rect);
        }
        k = bolt_s16((int32_t)k - 1);
    }
    (void)msh_draw_clip_rect_nodirty(image, x, y, &g_otc.view_rect);
}

// [DR-1.0.1 #316] An explosion image at cell (x, y) (CP_316 C-5, D-10): the view saved,
// target_mode 1 on (x, y), centred; the step s = w - w / 5 - 1 (w the image's width); its top left
// ((x - vx) x 24 + 20 - w / 2, (y - vy) x 24 + 19 - h / 2). Each timer tick: the cursor erased,
// input_get, with PREFS.button_anims the target buttons' MDA labels (gui_update_anims), the map
// redrawn; the radius r grows by s until a drawn r exceeds 24 x radius - 24, then shrinks to 0
// (the image alone at r 0, else explosion_draw), each step after the first held until
// g_combat_pause_until = g_timer_ticks + delay, 16-bit (RL-6, kept). The view restored,
// target_mode 0. A map of width 0, and s below 1 (an image under 2 pixels wide, whose loop never
// ends), are proc_fatal(FATAL_PORT, 0, "explosion_anim_play") at entry (AD-12 (b), (e)). Returns 1.
// Original: OTC explosion_anim_play (OVL22:01D8)
int16_t explosion_anim_play(int16_t x, int16_t y, uint8_t *image, int16_t radius, int16_t delay)
{
    SJ_TRACE_FN();
    const char *fn = "explosion_anim_play";
    int16_t w = bolt_width(fn);
    uint16_t iw = le16(image + MSH_W);
    uint16_t ih = le16(image + MSH_H);
    int16_t s = bolt_s16((int32_t)iw - iw / BLAST_STEP_DIV - 1);
    if (s < 1) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    int16_t save_cell = g_otc.view_cell;
    int16_t save_row = g_otc.view_row;
    int16_t save_col = g_otc.view_col;
    g_otc.target_mode = 1;
    g_otc.target_x = x;
    g_otc.target_y = y;
    combat_view_center(x, y);
    int16_t r = 0;
    int16_t px = bolt_s16(((int32_t)x - g_otc.view_cell % w) * CELL_PX + BLAST_X - (iw >> 1));
    int16_t py = bolt_s16(((int32_t)y - g_otc.view_cell / w) * CELL_PX + BLAST_Y - (ih >> 1));
    int16_t widest = bolt_s16((int32_t)radius * CELL_PX - CELL_PX);
    uint8_t held = 0;
    uint8_t phase = 0;
    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    bool done = false;
    while (!done) {
        bolt_tick();
        mouse_cursor_erase();
        (void)input_get(&ev);
        if (g_prefs.button_anims != 0) {
            gui_update_anims(g_otc.target_buttons);
        }
        bolt_redraw();
        if (phase == 0) {
            if (r == 0) {
                (void)msh_draw_clip_rect_nodirty(image, px, py, &g_otc.view_rect);
            } else {
                explosion_draw(px, py, image, r, s);
                held = (uint8_t)(held + 1);
            }
            if (widest < r) {
                phase = (uint8_t)(phase + 1);
            }
        } else if (r < 1) {
            (void)msh_draw_clip_rect_nodirty(image, px, py, &g_otc.view_rect);
            phase = (uint8_t)(phase + 1);
            held = (uint8_t)(held + 1);
        } else {
            explosion_draw(px, py, image, r, s);
            held = (uint8_t)(held + 1);
        }
        if (held == 1) {
            g_otc.pause_until = (uint16_t)(g_timer_ticks + (uint16_t)delay);
            held = 2;
        } else if (held != 0 && g_otc.pause_until <= g_timer_ticks) {
            held = 0;
        }
        if (held == 0) {
            r = phase == 0 ? bolt_s16((int32_t)r + s) : bolt_s16((int32_t)r - s);
        }
        if (held == 0 && phase > 1) {
            done = true;
        }
        bolt_present();
    }
    g_otc.view_cell = save_cell;
    g_otc.view_row = save_row;
    g_otc.view_col = save_col;
    g_otc.target_mode = 0;
    return 1;
}

// ------------------------------------------------------------------------------ OVL23

// [DR-1.0.1 #316] cone_of_cold's trail (CP_316 C-5, D-11; TA-1.0.1.10 §4.8's #329 bullet, AD-19):
// from the map pixel (x1, y1) and towards the head (x2, y2), both taken into the view of view_cell
// (- its corner x 24, + 12 and the scroll dx, dy), steps of 2 x (step_x, step_y), the image drawn
// at each, clipped to the view. The loop keeps the original's test, more than 8 pixels from the
// head on either axis (16-bit), and with GD-1.0.1 PD-91 also ends when the trail lies more than 8
// pixels past the head on the main axis, the one whose step is +-8 (x when |step_x| >= |step_y|),
// the difference in 16 bits; both are tested before each step, so the first image more than 8
// pixels past the head is drawn and none after it, and no call the original ends meets the added
// test. A map of width 0 is proc_fatal(FATAL_PORT, 0, "cone_trail_draw") before the division
// (AD-12 (b)). Original: OTC cone_trail_draw (OVL23:0000)
void cone_trail_draw(int16_t x1, int16_t y1, int16_t x2, int16_t y2, int16_t view_cell, int16_t dx,
                     int16_t dy, int16_t step_x, int16_t step_y, uint8_t *image)
{
    SJ_TRACE_FN();
    int16_t w = bolt_width("cone_trail_draw");
    int16_t col = (int16_t)(view_cell % w);
    int16_t row = (int16_t)(view_cell / w);
    int16_t x = bolt_s16((int32_t)x1 - (int32_t)col * CELL_PX + CELL_HALF + dx);
    int16_t y = bolt_s16((int32_t)y1 - (int32_t)row * CELL_PX + CELL_HALF + dy);
    int16_t hx = bolt_s16((int32_t)x2 - (int32_t)col * CELL_PX + CELL_HALF + dx);
    int16_t hy = bolt_s16((int32_t)y2 - (int32_t)row * CELL_PX + CELL_HALF + dy);
    bool x_main = bolt_abs16(step_x) >= bolt_abs16(step_y);
    int32_t sign = x_main ? (step_x > 0) - (step_x < 0) : (step_y > 0) - (step_y < 0);
    while (bolt_abs16(bolt_s16((int32_t)hx - x)) > CONE_NEAR ||
           bolt_abs16(bolt_s16((int32_t)hy - y)) > CONE_NEAR) {
        // GD-1.0.1 PD-91 (AD-19): the trail more than 8 pixels past the head on the main axis.
        int16_t past = x_main ? bolt_s16((int32_t)x - hx) : bolt_s16((int32_t)y - hy);
        if (bolt_s16((int32_t)past * sign) > CONE_NEAR) {
            break;
        }
        x = bolt_s16((int32_t)x + (int32_t)step_x * 2);
        y = bolt_s16((int32_t)y + (int32_t)step_y * 2);
        (void)msh_draw_clip_rect_nodirty(image, x, y, &g_otc.view_rect);
    }
}

// [DR-1.0.1 #316] CONE OF COLD from cell (x1, y1) through (x2, y2) (CP_316 C-5, D-11): the list
// "lgt dmg" of 90 figure indexes (error_exit(6Fh)), "icestrm" (error_exit(73h), behind C2's
// FATAL_FILE for the required ICESTRM.MSH); the end length unbounded cell steps from the target
// along the line from the caster; target_mode 1 on the target, centred; the head flies in pixels
// from the target's corner to the end's at speed 8, with no step on the first tick. Each timer
// tick in flight: the head's cell as the projectile's; an opaque one stops it, else the view
// scrolls at its edge (P5.69, kept); the head's cell at x 1 or less, past w - 2, y below 2 or past
// h - 2 ends it at once without that tick's draw. The cursor erased, input_get; in flight and in
// the closing pause the map redrawn and the trail drawn (cone_trail_draw); in flight a new cell
// lists the first figure alive there, any side and level (§13 line 575, kept), and counts down
// length, its end a stop. A stop starts the closing pause, end = g_combat_ticks + 4 (16-bit), done
// at the first tick whose counter is above it; with GD-1.0.1 PD-15 (TA-1.0.1.10 §4.8's #329
// bullet, AD-19) the end 65535 (a stop at 65531), which the counter never passes, is also done
// once the counter is below the stop, at its wrap to 0; a stop at 65532-65535 is done at once,
// the original's (RL-6). The view restored, target_mode 0, the image freed; each listed figure
// takes figure_spell_damage(fig, damage, 4, 5, 0, 5); the list freed. A map of width 0 is
// proc_fatal(FATAL_PORT, 0, "cone_of_cold") at entry (AD-12 (b)), the head's cell goes through the
// accessor and a full list is proc_fatal before the write (AD-12 (c)). Returns the summed
// experience (32-bit). Original: OTC cone_of_cold (OVL23:010E)
int32_t cone_of_cold(int16_t x1, int16_t y1, int16_t x2, int16_t y2, int16_t damage, int16_t length)
{
    SJ_TRACE_FN();
    const char *fn = "cone_of_cold";
    int16_t w = bolt_width(fn);
    uint8_t *list = mem_alloc(str_cone_lgt_dmg, CONE_LIST);
    if (list == NULL) {
        error_exit(ERROR_CONE_LIST);
    }
    uint8_t *image = msh_load(str_cone_icestrm);
    if (image == NULL) {
        error_exit(ERROR_CONE_IMAGE);
    }
    int16_t n = 0;
    int8_t state = CONE_START;
    int16_t remaining = length;
    int16_t save_cell = g_otc.view_cell;
    int16_t save_row = g_otc.view_row;
    int16_t save_col = g_otc.view_col;
    LINE_STEP line;
    memset(&line, 0, sizeof line);
    line.x1 = x1;
    line.y1 = y1;
    line.x2 = x2;
    line.y2 = y2;
    line.speed = 1;
    line_step_init(&line);
    line.x = x2;
    line.y = y2;
    for (int16_t i = 0; i < remaining; i++) {
        line_step_unbounded(&line);
    }
    int16_t end_x = line.x;
    int16_t end_y = line.y;
    g_otc.target_mode = 1;
    g_otc.target_x = x2;
    g_otc.target_y = y2;
    combat_view_center(x2, y2);
    line.x2 = bolt_s16((int32_t)end_x * CELL_PX);
    line.y2 = bolt_s16((int32_t)end_y * CELL_PX);
    int16_t vc0 = g_otc.view_cell;
    line.speed = FLIGHT_SPEED;
    line.x1 = bolt_s16((int32_t)x2 * CELL_PX);
    line.y1 = bolt_s16((int32_t)y2 * CELL_PX);
    line_step_init(&line);
    int16_t scroll_y = 0;
    int16_t scroll_x = 0;
    int16_t last_y = -1;
    int16_t last_x = -1;
    uint16_t stop = 0;
    uint16_t end = 0;
    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    bool done = false;
    while (!done) {
        bolt_tick();
        if (state == CONE_FLYING && line_step(&line) != 0) {
            state = CONE_STOPPED;
        }
        if (state == CONE_START) {
            state = CONE_FLYING;
        }
        if (state == CONE_FLYING) {
            int16_t px = 0;
            int16_t py = 0;
            bolt_point_cell(w, vc0, line.x, line.y, scroll_x, scroll_y, &px, &py);
            if (bolt_opaque(g_otc.target_x, g_otc.target_y, NULL, fn)) {
                state = CONE_STOPPED;
            }
            if (state == CONE_FLYING) {
                px = bolt_s16((int32_t)px + VIEW_X0);
                py = bolt_s16((int32_t)py + VIEW_Y0);
                bolt_scroll(w, px, py, &scroll_x, &scroll_y);
            }
        }
        if (g_otc.target_x <= 1 || (int16_t)(g_otc.map->h.width - CONE_EDGE) < g_otc.target_x ||
            g_otc.target_y < CONE_EDGE ||
            (int16_t)(g_otc.map->h.height - CONE_EDGE) < g_otc.target_y) {
            break;
        }
        mouse_cursor_erase();
        (void)input_get(&ev);
        if (state == CONE_FLYING || state == CONE_PAUSE_STATE) {
            bolt_redraw();
            cone_trail_draw(bolt_s16((int32_t)x2 * CELL_PX), bolt_s16((int32_t)y2 * CELL_PX),
                            line.x, line.y, vc0, scroll_x, scroll_y, line.dir_x, line.dir_y, image);
            int16_t tx = g_otc.target_x;
            int16_t ty = g_otc.target_y;
            if (state == CONE_FLYING && (last_x != tx || last_y != ty)) {
                for (int16_t j = 0; j < g_otc.figure_count; j++) {
                    const FIGURE *f = &g_otc.figures[j];
                    if (f->alive != 0 && f->pos.x == tx && f->pos.y == ty) {
                        if (n >= CONE_LIST) {
                            proc_fatal(FATAL_PORT, 0, fn);
                        }
                        list[n] = (uint8_t)j;
                        n = (int16_t)(n + 1);
                        break;
                    }
                }
                remaining = bolt_s16((int32_t)remaining - 1);
                if (remaining == 0) {
                    state = CONE_STOPPED;
                }
                last_x = tx;
                last_y = ty;
            }
        }
        if (state == CONE_STOPPED) {
            state = CONE_PAUSE_STATE;
            stop = g_otc.ticks;
            end = (uint16_t)(stop + CONE_PAUSE);
        }
        if (state == CONE_PAUSE_STATE) {
            // GD-1.0.1 PD-15 (AD-19): the end 65535 is also done at the counter's wrap to 0.
            if (g_otc.ticks > end || (end == CONE_LAST_TICK && g_otc.ticks < stop)) {
                done = true;
            }
        }
        bolt_present();
    }
    g_otc.view_cell = save_cell;
    g_otc.view_row = save_row;
    g_otc.view_col = save_col;
    g_otc.target_mode = 0;
    mem_free(image, str_cone_icestrm);
    uint32_t xp = 0;
    for (int16_t i = 0; i < n; i++) {
        xp += (uint32_t)figure_spell_damage(&g_otc.figures[list[i]], damage, CONE_CATEGORY,
                                            CONE_KIND, 0, CONE_SPELL_LEVEL);
    }
    mem_free(list, NULL);
    return (int32_t)xp;
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
