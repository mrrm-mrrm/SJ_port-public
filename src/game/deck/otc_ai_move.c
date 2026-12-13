// [DR-1.0.1 #319] game/deck's OVL26 (TA-1.0.1.10 §4.1, §4.2, §4.9, §4.11, AD-4, AD-5, AD-12,
// AD-21; GD-1.0.1 RL-1, RL-4, RL-5, PD-33, PD-92, PD-93, §13; coding plan CP_319 C-2 to C-6, D-1 to
// D-8): the computer's movement and casting, ai_path_step, char_badly_hurt, ai_goal_scatter,
// ai_goal_find, ai_cloud_at, ai_path_build, char_has_disabling_attack, ai_move_plan, ai_target_at,
// ai_face_goal and ai_spell_cast (SJ_decomp src/otc/OVL26.c; docs/game/otc-fight.md "Moving and
// casting: OVL26 (P5.68)", "Globals, quirks and evidence of the movement (P5.68)"), as the
// originals in their offset order, with the table and the string they read. They draw into OTC's
// buffer, which keeps no save-under (AD-13's #306 line), and open no box of their own.
#include "game/deck/deck.h"
#include "deck_internal.h"

#include "audio/audio.h"
#include "engine/draw/draw.h"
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

// snprintf and memchr are bounded here; the analyzer asks for Annex K's _s forms, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// The original's constants (CP_319 C-2 to C-6, D-1 to D-8): the cell flags, the clouds, the ai
// bits, the tactic and the state the computer holds, the actions, the search modes, the rings, the
// path's length, the scatter, the door sides, the far distance, the draws' sides, the facings,
// the classes and their slots, the colour, the sound and the error code.
enum {
    CELL_DOOR = 0x02,
    CELL_VISIBLE = 0x04,
    CELL_STAIRS = 0x08,
    CLOUD_SLEEP = 0x39,
    CLOUD_GAS = 0x3A,
    FIGURE_INVISIBLE = 0x01,
    AI_NO_CLOUDS = 0x02,
    AI_HOLDS = 0x04,
    TACTIC_HOLD = 3,
    STATE_PATH = 4,
    ACTION_CURE = 3,
    ACTION_CURE_OR = 4,
    ACTION_FLEE = 8,
    MODE_AWAY = 0,
    MODE_TOWARD = 1,
    MODE_CLEAR = 2,
    MODE_HURT = 3,
    MODE_ABLE = 4,
    RINGS = 18,
    PATH_MAX = 24,
    PATH_CODES = 8,
    PATH_OPTIONS = 3,
    SCATTER_SIDES = 8,
    SCATTER_EXCLUDED = 3,
    DOOR_SIDES = 4,
    DOOR_SIDE_SCATTERED = 200,
    DOOR_SIDE_LIMIT = 99,
    DOOR_ABOVE = 2,
    DOOR_RIGHT = 4,
    DOOR_BELOW = 1,
    DOOR_LEFT = 3,
    CLEAR_STEP = 8,
    DISTANCE_FAR = 999,
    DISTANCE_SCALE = 10,
    HURT_LOST = 8,
    HURT_PART = 3,
    PERCENT = 100,
    HALF = 50,
    FACING_N = 0,
    FACING_S = 1,
    FACING_W = 2,
    FACING_E = 3,
    CLASS_MAGE = 0x20,
    MAGE_SLOTS = 69,
    CLERIC_SLOTS = 37,
    TARGET_ANY = 1,
    COLOR_MESSAGE = 0x0F,
    SOUND_CAST = 0x1A,
    SOUND_VOLUME = 6000,
    SOUND_PAN = 6001,
    ERROR_PATH_CODE = 0x5D
};

// OTC DGROUP 207E, g_ai_door_exclude: for a door side 1-4, the three scatter directions back
// through the door (CP_319 C-2).
static const uint8_t g_ai_door_exclude[DOOR_SIDES * SCATTER_EXCLUDED] = {0, 1, 2, 4, 5, 6,
                                                                         2, 3, 4, 0, 7, 6};

// OTC DGROUP 208A (OVL17's copy at 1B14 stays in otc_cast.c).
static const char str_ai_casts_a_fmt[] = "%s CASTS A %s"; /* 208A */

// ai_goal_scatter's eight offsets (x, y) for draws 0-7: NW, N, NE, E, SE, S, SW, W (code in the
// original: CP_319 C-2).
static const int8_t scatter_offset[SCATTER_SIDES][2] = {{-8, -8}, {0, -8}, {8, -8}, {8, 0},
                                                        {8, 8},   {0, 8},  {-8, 8}, {-8, 0}};

// ------------------------------------------------------------------------------ the helpers

// A sum or product as the original's 16-bit register keeps it.
static int16_t move_s16(int32_t v)
{
    uint16_t u = (uint16_t)((uint32_t)v & 0xFFFFu);
    return u < 0x8000u ? (int16_t)u : (int16_t)((int32_t)u - 0x10000);
}

// The original's 16-bit |v| (cwd; xor; sub): -32768 stays.
static int16_t move_abs16(int16_t v) { return v < 0 ? move_s16(-(int32_t)v) : v; }

// A draw of rng x sides / 8000h, the original's rand() x n / 8000h (CP_319 D-1).
static int16_t move_rand(BorlandRand *rng, int16_t sides)
{
    return (int16_t)((int32_t)brand_rand(rng) * sides / 0x8000);
}

// The cell (x, y) of map through the accessor (TA-1.0.1.10 §4.4; AD-12 (c)), the index in 32 bits.
static const OML_CELL *move_cell(const OML_LEVEL *map, int16_t x, int16_t y, const char *fn)
{
    return deck_oml_cell(map, (int32_t)x + (int32_t)y * (int32_t)map->h.width, fn);
}

// [DR-1.0.1 #319] GD-1.0.1 PD-93 (TA-1.0.1.10 §4.9, AD-21; CP_319 C-5 (c), D-3): a door (2) at the
// ring cell (x, y) of map. A linear index, formed in 32 bits from the signed x and y, outside 0 to
// width x height - 1 has no door and is not read, and the walk goes on; a row-wrapped index inside
// the cells is read through the accessor, as the original's. Port-only, untraced.
static bool ring_door_at(const OML_LEVEL *map, int16_t x, int16_t y)
{
    int32_t index = (int32_t)x + (int32_t)y * (int32_t)map->h.width;
    if (index < 0 || index >= (int32_t)map->h.width * (int32_t)map->h.height) {
        return false;
    }
    return (deck_oml_cell(map, index, "ai_goal_find")->flags & CELL_DOOR) != 0;
}

// No cloud (39h, then 3Ah) at (x, y) on the shown level (s->level: GD-1.0.1 §13, kept).
static bool ring_clear_at(const OtcState *s, int16_t x, int16_t y)
{
    return combat_effect_at(s, x, y, s->level, CLOUD_SLEEP) == 0 &&
           combat_effect_at(s, x, y, s->level, CLOUD_GAS) == 0;
}

// ai_goal_find's mode 1 (CP_319 D-3): rings 1-18 around the active figure, each side 2c + 1 cells
// starting one past the last side's end (one past each corner: GD-1.0.1 §13, kept); the first door
// gives the cell one beyond it, outward, and ai_door_side (above 2, right 4, below 1, left 3). 1
// when found.
static bool ring_doors(OtcState *s, int16_t *gx, int16_t *gy)
{
    const OML_LEVEL *map = s->map;
    for (int16_t c = 1; c <= RINGS; c++) {
        int16_t x = move_s16((int32_t)s->active_pos->x - c);
        int16_t y = move_s16((int32_t)s->active_pos->y - c);
        int16_t len = (int16_t)(2 * c + 1);
        for (int16_t k = 0; k < len; k++) {
            if (ring_door_at(map, x, y)) {
                *gx = x;
                *gy = move_s16((int32_t)y - 1);
                s->ai_door_side = DOOR_ABOVE;
                return true;
            }
            x = move_s16((int32_t)x + 1);
        }
        for (int16_t k = 0; k < len; k++) {
            if (ring_door_at(map, x, y)) {
                *gx = move_s16((int32_t)x + 1);
                *gy = y;
                s->ai_door_side = DOOR_RIGHT;
                return true;
            }
            y = move_s16((int32_t)y + 1);
        }
        for (int16_t k = 0; k < len; k++) {
            if (ring_door_at(map, x, y)) {
                *gx = x;
                *gy = move_s16((int32_t)y + 1);
                s->ai_door_side = DOOR_BELOW;
                return true;
            }
            x = move_s16((int32_t)x - 1);
        }
        for (int16_t k = 0; k < len; k++) {
            if (ring_door_at(map, x, y)) {
                *gx = move_s16((int32_t)x - 1);
                *gy = y;
                s->ai_door_side = DOOR_LEFT;
                return true;
            }
            y = move_s16((int32_t)y - 1);
        }
    }
    return false;
}

// ai_goal_find's mode 2 (CP_319 D-3): the same rings; the first cell without a cloud on the shown
// level gives the cell 8 further out. The right column has no break: x grows by 8 for each cell
// left in it, the found one included, and its cloud tests go on (GD-1.0.1 §13, kept). 1 when found.
static bool ring_clears(const OtcState *s, int16_t *gx, int16_t *gy)
{
    for (int16_t c = 1; c <= RINGS; c++) {
        int16_t x = move_s16((int32_t)s->active_pos->x - c);
        int16_t y = move_s16((int32_t)s->active_pos->y - c);
        int16_t len = (int16_t)(2 * c + 1);
        bool found = false;
        for (int16_t k = 0; k < len && !found; k++) {
            if (ring_clear_at(s, x, y)) {
                found = true;
                y = move_s16((int32_t)y - CLEAR_STEP);
            } else {
                x = move_s16((int32_t)x + 1);
            }
        }
        if (!found) {
            for (int16_t k = 0; k < len; k++) {
                if (ring_clear_at(s, x, y)) {
                    found = true;
                }
                if (found) {
                    x = move_s16((int32_t)x + CLEAR_STEP);
                } else {
                    y = move_s16((int32_t)y + 1);
                }
            }
        }
        for (int16_t k = 0; k < len && !found; k++) {
            if (ring_clear_at(s, x, y)) {
                found = true;
                y = move_s16((int32_t)y + CLEAR_STEP);
            } else {
                x = move_s16((int32_t)x - 1);
            }
        }
        for (int16_t k = 0; k < len && !found; k++) {
            if (ring_clear_at(s, x, y)) {
                found = true;
                x = move_s16((int32_t)x - CLEAR_STEP);
            } else {
                y = move_s16((int32_t)y - 1);
            }
        }
        if (found) {
            *gx = x;
            *gy = y;
            return true;
        }
    }
    return false;
}

// TA-1.0.1.10 AD-12 (c) (CP_306 D-7's rule; CP_319 C-5): a name of size bytes when it holds a NUL,
// else proc_fatal(FATAL_PORT, 0, "ai_spell_cast") before its format reads past the field.
static const char *cast_name(const char *name, size_t size)
{
    if (memchr(name, '\0', size) == NULL) {
        proc_fatal(FATAL_PORT, 0, "ai_spell_cast");
    }
    return name;
}

// [DR-1.0.1 #319] GD-1.0.1 PD-92, ai_spell_cast's half (TA-1.0.1.10 §4.9, AD-21; CP_319 C-5,
// D-8): the memorized count index names in c, by the spell scans' by-name readings (GD-1.0.1 RL-5):
// class 20h 0-68 of mage_memorized and 69 as cleric_memorized[0]; any other class 0-36 of
// cleric_memorized and 37 as mage_spellbook[0]. Any other index is proc_fatal(FATAL_PORT, 0,
// "ai_spell_cast") (AD-12 (c)): no shipped figure forms one.
static uint8_t *cast_slot(CHARACTER *c, int16_t index)
{
    uint8_t *slot = NULL;
    if (c->class_bits == CLASS_MAGE) {
        if (index >= 0 && index < MAGE_SLOTS) {
            slot = &c->mage_memorized[index];
        } else if (index == MAGE_SLOTS) {
            slot = &c->cleric_memorized[0];
        }
    } else {
        if (index >= 0 && index < CLERIC_SLOTS) {
            slot = &c->cleric_memorized[index];
        } else if (index == CLERIC_SLOTS) {
            slot = &c->mage_spellbook[0];
        }
    }
    if (slot == NULL) {
        proc_fatal(FATAL_PORT, 0, "ai_spell_cast");
    }
    return slot;
}

// ------------------------------------------------------------------------------ the rules

// [DR-1.0.1 #319] One step of the computer's path (ai_turn's states 3 and 4; CP_319 D-4): while
// ai_path_step is below ai_path_len (unsigned), the code at it (above 7: error_exit(5Dh), kept
// though ai_path_build writes 0-7) through figure_move_n, _s, _w, _e, _ne, _nw, _se or _sw on
// active_pos with the facing (N, NE, NW 0; S, SE, SW 1; W 2; E 3), the step + 1 and moves - 1.
// Then always: stairs (8) under the figure, or the figure holding (ai bit 2, or tactic 3) with an
// enemy adjacent (combat_enemy_adjacent, which sets adjacent_x/_y), end the path (step = len). The
// cell through the accessor (AD-12 (c)). Original: OTC ai_path_step (OVL26:0000)
void ai_path_step(void)
{
    SJ_TRACE_FN();
    OtcState *s = &g_otc;
    if (s->ai_path_step < s->ai_path_len) {
        uint8_t code = s->ai_path[s->ai_path_step];
        if (code >= PATH_CODES) {
            error_exit(ERROR_PATH_CODE);
        }
        FIGURE_POS *p = s->active_pos;
        switch (code) {
        case 0:
            figure_move_n(p);
            p->facing = FACING_N;
            break;
        case 1:
            figure_move_s(p);
            p->facing = FACING_S;
            break;
        case 2:
            figure_move_w(p);
            p->facing = FACING_W;
            break;
        case 3:
            figure_move_e(p);
            p->facing = FACING_E;
            break;
        case 4:
            figure_move_ne(p);
            p->facing = FACING_N;
            break;
        case 5:
            figure_move_nw(p);
            p->facing = FACING_N;
            break;
        case 6:
            figure_move_se(p);
            p->facing = FACING_S;
            break;
        default:
            figure_move_sw(p);
            p->facing = FACING_S;
            break;
        }
        s->ai_path_step = (uint8_t)(s->ai_path_step + 1);
        s->moves = move_s16((int32_t)s->moves - 1);
    }
    const FIGURE_POS *a = s->active_pos;
    if ((move_cell(s->map, a->x, a->y, "ai_path_step")->flags & CELL_STAIRS) != 0) {
        s->ai_path_step = s->ai_path_len;
    }
    if (((s->active->ai & AI_HOLDS) != 0 || s->ai_tactic == TACTIC_HOLD) &&
        combat_enemy_adjacent(s) != 0) {
        s->ai_path_step = s->ai_path_len;
    }
}

// [DR-1.0.1 #319] 1 when c has lost more than 8 hit points, or more than a third of hp_max (C's
// truncation, the original's idiv), else 0 (CP_319 D-2). Its parameters only (TA-1.0.1.10 §4.11).
// Original: OTC char_badly_hurt (OVL26:0172)
int16_t char_badly_hurt(CHARACTER *c)
{
    SJ_TRACE_FN();
    int16_t lost = move_s16((int32_t)c->hp_max - c->hp);
    int16_t hurt = lost > HURT_LOST ? 1 : 0;
    if (c->hp_max / HURT_PART < lost) {
        hurt = 1;
    }
    return hurt;
}

// [DR-1.0.1 #319] The goal (x, y) moved 8 cells in a direction drawn from rng (rand(8): NW, N, NE,
// E, SE, S, SW, W), redrawn while it is one of door_side's three back through the door
// (g_ai_door_exclude); one draw per try (CP_319 D-2). A door_side outside 1-4, which ai_path_build
// never passes, is proc_fatal(FATAL_PORT, 0, "ai_goal_scatter") before the table's read (AD-12
// (c)). A rule function on s and rng, reading neither field of s (TA-1.0.1.10 §4.11). Original: OTC
// ai_goal_scatter (OVL26:01A9)
void ai_goal_scatter(const OtcState *s, int16_t *x, int16_t *y, int16_t door_side, BorlandRand *rng)
{
    SJ_TRACE_FN();
    (void)s;
    if (door_side < 1 || door_side > DOOR_SIDES) {
        proc_fatal(FATAL_PORT, 0, "ai_goal_scatter");
    }
    const uint8_t *excluded = &g_ai_door_exclude[(door_side - 1) * SCATTER_EXCLUDED];
    int16_t d = 0;
    do {
        d = move_rand(rng, SCATTER_SIDES);
    } while (d == excluded[0] || d == excluded[1] || d == excluded[2]);
    *x = move_s16((int32_t)*x + scatter_offset[d][0]);
    *y = move_s16((int32_t)*y + scatter_offset[d][1]);
}

// [DR-1.0.1 #319] The computer's goal cell (CP_319 D-3, D-5): ai_door_side cleared; the own area
// (the active cell's) and side (the order figure's) read. Modes 0 and 4: the nearest figure of
// another side, alive (4: able) on the active figure's level; 3: the nearest of its own side,
// alive, with a char_badly_hurt member (each member read, tested and freed; the loop stops at the
// first hurt one), the active figure itself among them (GD-1.0.1 §13, kept). A candidate not
// invisible counts when its cell's area is the own one or, kept, cells[area] is visible (4)
// (GD-1.0.1 §13). Distance isqrt_long((10 dx)^2 + (10 dy)^2), 10 x d and |d| in 16 bits, the
// squares in 32; strictly below the best (from 999, unsigned) wins. Mode 1: the door rings
// (ring_doors), GD-1.0.1 PD-93 outside the cells; any other: the cloud-free rings (ring_clears).
// Nothing found: x -1 and y 0 (AD-12 (d), #331's line: no reader uses y with x -1). The cells
// through the accessor (AD-12 (c)); the order's figure through deck_order_side. A rule function on
// s (TA-1.0.1.10 §4.11). Original: OTC ai_goal_find (OVL26:02AF)
void ai_goal_find(OtcState *s, int16_t *x, int16_t *y, int16_t mode)
{
    SJ_TRACE_FN();
    const char *fn = "ai_goal_find";
    s->ai_door_side = 0;
    int16_t gx = -1;
    int16_t gy = 0;
    const FIGURE_POS *a = s->active_pos;
    uint8_t own_area = move_cell(s->map, a->x, a->y, fn)->area;
    uint8_t side = deck_order_side(s, fn);
    if (mode == MODE_TOWARD) {
        (void)ring_doors(s, &gx, &gy);
    } else if (mode != MODE_AWAY && mode != MODE_HURT && mode != MODE_ABLE) {
        (void)ring_clears(s, &gx, &gy);
    } else {
        uint16_t best = DISTANCE_FAR;
        for (int16_t i = 0; i < s->figure_count; i++) {
            FIGURE *f = &s->figures[i];
            bool candidate = ((mode == MODE_AWAY || mode == MODE_ABLE) && f->side != side) ||
                             (mode == MODE_HURT && f->side == side);
            if (!candidate) {
                continue;
            }
            uint8_t count = mode == MODE_ABLE ? f->able : f->alive;
            if (count == 0 || f->pos.level != a->level) {
                continue;
            }
            if (mode == MODE_HURT) {
                int16_t m = 0;
                for (; m < (int16_t)f->members; m++) {
                    CHARACTER *c = figure_member_read(s, f, m);
                    int16_t hurt = char_badly_hurt(c);
                    mem_free(c, NULL);
                    if (hurt != 0) {
                        break;
                    }
                }
                if (m == (int16_t)f->members) {
                    continue;
                }
            }
            uint8_t area = move_cell(s->map, f->pos.x, f->pos.y, fn)->area;
            if ((f->flags & FIGURE_INVISIBLE) != 0) {
                continue;
            }
            if ((deck_oml_cell(s->map, area, fn)->flags & CELL_VISIBLE) == 0 && area != own_area) {
                continue;
            }
            int16_t dx = move_abs16(
                move_s16((int32_t)a->x * DISTANCE_SCALE - (int32_t)f->pos.x * DISTANCE_SCALE));
            int16_t dy = move_abs16(
                move_s16((int32_t)a->y * DISTANCE_SCALE - (int32_t)f->pos.y * DISTANCE_SCALE));
            uint32_t sum = (uint32_t)((int32_t)dy * dy) + (uint32_t)((int32_t)dx * dx);
            uint16_t d = (uint16_t)isqrt_long(sum);
            if (d < best) {
                gx = f->pos.x;
                gy = f->pos.y;
                best = d;
            }
        }
    }
    *x = gx;
    *y = gy;
}

// [DR-1.0.1 #319] 1 when a cloud (39h, then 3Ah: combat_effect_at) lies on pos's cell and level,
// else 0 (CP_319 D-2). A rule function on s (TA-1.0.1.10 §4.11). Original: OTC ai_cloud_at
// (OVL26:0909)
int16_t ai_cloud_at(const OtcState *s, FIGURE_POS *pos)
{
    SJ_TRACE_FN();
    if (combat_effect_at(s, pos->x, pos->y, pos->level, CLOUD_SLEEP) == 0 &&
        combat_effect_at(s, pos->x, pos->y, pos->level, CLOUD_GAS) == 0) {
        return 0;
    }
    return 1;
}

// One option of ai_path_build's step: the cloud cell's change (added to the accumulating cloud
// copy) and the path code (N0 S1 W2 E3 NE4 NW5 SE6 SW7).
typedef struct PathOption {
    int8_t cloud_dx, cloud_dy;
    uint8_t code;
} PathOption;

// The eight branches' three options each, in the original's order (OVL26.c lines 594-1003): N, S
// (dx 0), W, E (dy 0), NW, SW (dx < 0), NE, SE. In the NE branch the N option tests the cloud at
// (x + 2, y - 1) (GD-1.0.1 §13, kept).
enum { BR_N, BR_S, BR_W, BR_E, BR_NW, BR_SW, BR_NE, BR_SE, BRANCHES };
static const PathOption path_options[BRANCHES][PATH_OPTIONS] = {
    {{0, -1, 0}, {-1, 0, 5}, {2, 0, 4}},  {{0, 1, 1}, {-1, 0, 7}, {2, 0, 6}},
    {{-1, 0, 2}, {0, -1, 5}, {0, 2, 7}},  {{1, 0, 3}, {0, -1, 4}, {0, 2, 6}},
    {{-1, -1, 5}, {1, 0, 0}, {-1, 1, 2}}, {{-1, 1, 7}, {0, -1, 2}, {1, 1, 1}},
    {{1, -1, 4}, {0, 1, 3}, {1, -1, 0}},  {{1, 1, 6}, {0, -1, 3}, {-1, 1, 1}}};

// Each code's step (dx, dy) and step check.
static const int8_t path_step_of[PATH_CODES][2] = {{0, -1}, {0, 1},   {-1, 0}, {1, 0},
                                                   {1, -1}, {-1, -1}, {1, 1},  {-1, 1}};
static int16_t (*const path_check[PATH_CODES])(FIGURE_POS *) = {
    figure_step_check_n,  figure_step_check_s,  figure_step_check_w,  figure_step_check_e,
    figure_step_check_ne, figure_step_check_nw, figure_step_check_se, figure_step_check_sw};

// The path's end: moves the saved undo_moves, ai_path_len the steps, ai_path_step 0, ai_door_side
// 0.
static void path_end(OtcState *s, int16_t moves)
{
    s->moves = moves;
    s->ai_path_len = s->ai_path_step;
    s->ai_path_step = 0;
    s->ai_door_side = 0;
}

// [DR-1.0.1 #319] g_ai_path built greedily toward (x, y) (CP_319 D-4): mode 0 mirrors the aim
// through the active cell (away), keeping the goal for the range test, which ai_door_side nonzero
// skips: mode 0 ends when |dx| or |dy| to the goal reaches range[0], the others when both are
// within it. With ai_door_side 1-98 and the aim within a cell on both axes, ai_goal_scatter moves
// it (g_rand) and the side becomes 200. Per step the branch's three options in turn: without ai bit
// 1, the cloud test on the accumulating copy (ai_cloud_at), then the step check (which may cost a
// move in phase 1 and opens door_locked_dialog on a locked door: kept) on the other copy; none
// passes: the path ends. It also ends at the aim, when the steps equal undo_moves (16 bits), or at
// 24. Then moves = undo_moves as at the start (GD-1.0.1 §13), ai_path_len, ai_path_step 0 and
// ai_door_side 0. Original: OTC ai_path_build (OVL26:095F)
void ai_path_build(int16_t x, int16_t y, int16_t mode)
{
    SJ_TRACE_FN();
    OtcState *s = &g_otc;
    int16_t goal_x = x;
    int16_t goal_y = y;
    if (mode == MODE_AWAY) {
        int16_t mx = move_s16((int32_t)s->active_pos->x - x);
        int16_t my = move_s16((int32_t)s->active_pos->y - y);
        x = move_s16((int32_t)s->active_pos->x + mx);
        y = move_s16((int32_t)s->active_pos->y + my);
    }
    s->ai_path_step = 0;
    s->ai_path_len = 0;
    int16_t moves = s->undo_moves;
    int16_t cx = s->active_pos->x;
    int16_t cy = s->active_pos->y;
    FIGURE_POS check = *s->active_pos;
    FIGURE_POS cloud = *s->active_pos;
    for (;;) {
        check.y = cy;
        cloud.y = cy;
        if (s->ai_door_side == 0) {
            int16_t rx = move_abs16(move_s16((int32_t)goal_x - cx));
            int16_t ry = move_abs16(move_s16((int32_t)goal_y - cy));
            int16_t range = s->ai_item.range[0];
            bool done =
                mode == MODE_AWAY ? (range <= rx || range <= ry) : (rx <= range && ry <= range);
            if (done) {
                path_end(s, moves);
                return;
            }
        }
        int16_t dx = move_s16((int32_t)x - cx);
        int16_t dy = move_s16((int32_t)y - cy);
        cloud.x = cx;
        check.x = cx;
        if (s->ai_door_side != 0 && move_abs16(dx) < 2 && move_abs16(dy) < 2 &&
            s->ai_door_side < DOOR_SIDE_LIMIT) {
            ai_goal_scatter(s, &x, &y, s->ai_door_side, &g_rand);
            s->ai_door_side = DOOR_SIDE_SCATTERED;
            dx = move_s16((int32_t)x - cx);
            dy = move_s16((int32_t)y - cy);
        }
        int branch = BR_SE;
        if (dx == 0) {
            branch = dy < 0 ? BR_N : BR_S;
        } else if (dy == 0) {
            branch = dx < 0 ? BR_W : BR_E;
        } else if (dx < 1) {
            branch = dy < 1 ? BR_NW : BR_SW;
        } else if (dy < 1) {
            branch = BR_NE;
        }
        bool stepped = false;
        for (int k = 0; k < PATH_OPTIONS && !stepped; k++) {
            const PathOption *o = &path_options[branch][k];
            bool clear = true;
            if ((s->active->ai & AI_NO_CLOUDS) == 0) {
                cloud.x = move_s16((int32_t)cloud.x + o->cloud_dx);
                cloud.y = move_s16((int32_t)cloud.y + o->cloud_dy);
                clear = ai_cloud_at(s, &cloud) == 0;
            }
            if (path_check[o->code](&check) == 0 && clear) {
                cx = move_s16((int32_t)cx + path_step_of[o->code][0]);
                cy = move_s16((int32_t)cy + path_step_of[o->code][1]);
                s->ai_path[s->ai_path_step] = o->code;
                stepped = true;
            }
        }
        if (!stepped) {
            path_end(s, moves);
            return;
        }
        s->ai_path_step = (uint8_t)(s->ai_path_step + 1);
        if ((cx == x && cy == y) || (uint16_t)s->ai_path_step == (uint16_t)s->undo_moves ||
            s->ai_path_step == PATH_MAX) {
            path_end(s, moves);
            return;
        }
    }
}

// [DR-1.0.1 #319] 1 when c's first attack slot has flags_b 1 (mind blast), flags_a 20h, flags_c
// 40h (confusion) or flags_c 2000h, else 0 (CP_319 D-2). Its parameters only (TA-1.0.1.10 §4.11).
// Original: OTC char_has_disabling_attack (OVL26:1299)
int16_t char_has_disabling_attack(CHARACTER *c)
{
    SJ_TRACE_FN();
    const ATTACK *at = &c->attacks[0];
    if ((at->flags_b & 0x0001u) != 0 || (at->flags_a & 0x0020u) != 0 ||
        (at->flags_c & 0x0040u) != 0 || (at->flags_c & 0x2000u) != 0) {
        return 1;
    }
    return 0;
}

// [DR-1.0.1 #319] The computer's goal and path (ai_turn's state 0; CP_319 C-3, D-6). On a cloud
// without ai bit 1: ai_goal_find mode 2, its goal dropped, tactic 3 and ai_state 4, and GD-1.0.1
// PD-33: the path in mode 0 from the cell (condition, 0), the port parameter (TA-1.0.1.10 §4.9),
// whatever the action. Else action 3, or 4 with rand(100) below 50: mode 3; otherwise mode 4 for
// char_has_disabling_attack, else 0. None found (x -1): tactic 3, ai_state 4, mode 1 (a door); none
// either: a random cell, x then y each a sign draw (below 50 +) and a magnitude rand(undo_moves).
// Found: the path in mode 1, or 0 (keep away) when isqrt_long of the squared distances is below
// range[0] (unsigned). Action 8: mode 0. adjacent_x/_y the goal, then ai_path_build. Original: OTC
// ai_move_plan (OVL26:12E6)
void ai_move_plan(uint8_t condition)
{
    SJ_TRACE_FN();
    OtcState *s = &g_otc;
    int16_t gx = 0;
    int16_t gy = 0;
    int16_t to_x = 0;
    int16_t to_y = 0;
    int16_t mode = MODE_TOWARD;
    if ((s->active->ai & AI_NO_CLOUDS) == 0 && ai_cloud_at(s, s->active_pos) != 0) {
        ai_goal_find(s, &gx, &gy, MODE_CLEAR);
        s->ai_tactic = TACTIC_HOLD;
        s->ai_state = STATE_PATH;
        // GD-1.0.1 PD-33: (condition, 0) in mode 0, where the original reads ai_turn's registers
        // and an unset mode word.
        to_x = condition;
        to_y = 0;
        mode = MODE_AWAY;
    } else {
        bool hurt = s->ai_action == ACTION_CURE;
        if (!hurt && s->ai_action == ACTION_CURE_OR) {
            hurt = move_rand(&g_rand, PERCENT) < HALF;
        }
        if (hurt) {
            ai_goal_find(s, &gx, &gy, MODE_HURT);
        } else if (char_has_disabling_attack(s->active) == 0) {
            ai_goal_find(s, &gx, &gy, MODE_AWAY);
        } else {
            ai_goal_find(s, &gx, &gy, MODE_ABLE);
        }
        to_x = gx;
        to_y = gy;
        if (gx == -1) {
            s->ai_tactic = TACTIC_HOLD;
            s->ai_state = STATE_PATH;
            ai_goal_find(s, &gx, &gy, MODE_TOWARD);
            to_x = gx;
            to_y = gy;
            if (gx == -1) {
                int16_t ox = move_rand(&g_rand, PERCENT) < HALF
                                 ? move_rand(&g_rand, s->undo_moves)
                                 : move_s16(-(int32_t)move_rand(&g_rand, s->undo_moves));
                int16_t oy = move_rand(&g_rand, PERCENT) < HALF
                                 ? move_rand(&g_rand, s->undo_moves)
                                 : move_s16(-(int32_t)move_rand(&g_rand, s->undo_moves));
                to_x = move_s16((int32_t)s->active_pos->x + ox);
                to_y = move_s16((int32_t)s->active_pos->y + oy);
            }
        } else {
            int16_t dx = move_abs16(move_s16((int32_t)s->active_pos->x - gx));
            int16_t dy = move_abs16(move_s16((int32_t)s->active_pos->y - gy));
            uint32_t sum = (uint32_t)((int32_t)dy * dy) + (uint32_t)((int32_t)dx * dx);
            if ((uint16_t)isqrt_long(sum) < (uint16_t)s->ai_item.range[0]) {
                mode = MODE_AWAY;
            }
        }
    }
    if (s->ai_action == ACTION_FLEE) {
        mode = MODE_AWAY;
    }
    s->adjacent_x = to_x;
    s->adjacent_y = to_y;
    ai_path_build(to_x, to_y, mode);
}

// [DR-1.0.1 #319] The computer's target at its goal (CP_319 D-7): combat_line_of_sight from the
// active figure to (x, y); clear: target_figure_present in mode 1 (either side: GD-1.0.1 §13,
// kept), and when one is there, *target = target_figure_at (member 0's record; the caller frees it)
// and *figure its figure; 1 when found, else 0 with *target untouched. A rule function on s
// (TA-1.0.1.10 §4.11). Original: OTC ai_target_at (OVL26:1569)
int16_t ai_target_at(const OtcState *s, int16_t x, int16_t y, CHARACTER **target, FIGURE **figure)
{
    SJ_TRACE_FN();
    if (combat_line_of_sight(s, s->active_pos->x, s->active_pos->y, x, y) == 0) {
        return 0;
    }
    if (target_figure_present(s, TARGET_ANY, x, y) == 0) {
        return 0;
    }
    *target = target_figure_at(s, figure, x, y, TARGET_ANY);
    return 1;
}

// [DR-1.0.1 #319] The active figure turned toward adjacent_x/_y (CP_319 D-7): dx, dy in 16 bits;
// dx 0: N (0) for dy < 0, else S (1); dy 0: W (2) for dx < 0, else E (3); a diagonal faces by dy
// alone, S for dy > 0, else N (GD-1.0.1 §13, kept). Then the cursor erased, the map's three
// layers, the figures and the active frame drawn, the cursor drawn, the view marked dirty and
// presented. Original: OTC ai_face_goal (OVL26:15D8)
void ai_face_goal(void)
{
    SJ_TRACE_FN();
    OtcState *s = &g_otc;
    FIGURE_POS *p = s->active_pos;
    int16_t dx = move_s16((int32_t)s->adjacent_x - p->x);
    int16_t dy = move_s16((int32_t)s->adjacent_y - p->y);
    if (dx == 0) {
        p->facing = dy < 0 ? FACING_N : FACING_S;
    } else if (dy == 0) {
        p->facing = dx < 0 ? FACING_W : FACING_E;
    } else {
        p->facing = dy > 0 ? FACING_S : FACING_N;
    }
    mouse_cursor_erase();
    map_draw_tiles(s->map, (uint8_t *)s->tile_lib, s->view_cell);
    map_draw_dressings(s->map, (uint8_t *)s->dress_lib, s->view_cell);
    map_draw_danims(s->map, (uint8_t *)s->tnm_lib, s->view_cell);
    figures_draw((uint8_t *)s->icon_lib, s->view_cell);
    figure_draw_active_frame();
    mouse_cursor_draw();
    drawbuf_mark_dirty(&s->view_rect);
    drawbuf_present();
}

// [DR-1.0.1 #319] A computer member c (member of fig) casts ai_item (CP_319 C-6, D-8): only with
// adjacent_x/_y within range[0] of the active figure on both axes (signed); then GD-1.0.1 PD-92's
// half: the slot (int8_t)ai_item.ship_hit names (cast_slot; outside its bounds
// proc_fatal(FATAL_PORT, 0, "ai_spell_cast") before any change) - 1 untested, so 0 becomes 255
// (GD-1.0.1 §13); c written as member; "%s CASTS A %s" with g_otc.active's name (kept) and the
// spell's, both NUL-checked (AD-12 (c)), at 0Fh; sound 1Ah with the sound on; target's member 0
// read, item_effects_apply(c, it, target, &ai_item, active_pos, side 0: the computer's PRAYER
// blesses our side, kept), and the copy freed; c is not written after it (kept). Original: OTC
// ai_spell_cast (OVL26:16D2)
void ai_spell_cast(CHARACTER *c, FIGURE *target, FIGURE *fig, int16_t member)
{
    SJ_TRACE_FN();
    OtcState *s = &g_otc;
    int16_t dx = move_abs16(move_s16((int32_t)s->adjacent_x - s->active_pos->x));
    int16_t dy = move_abs16(move_s16((int32_t)s->adjacent_y - s->active_pos->y));
    if (dx > s->ai_item.range[0] || dy > s->ai_item.range[0]) {
        return;
    }
    uint8_t *slot = cast_slot(c, (int16_t)s->ai_item.ship_hit);
    *slot = (uint8_t)(*slot - 1);
    figure_member_write(s, c, fig, member);
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_ai_casts_a_fmt,
             cast_name(s->active->name, sizeof s->active->name),
             cast_name(s->ai_item.name, sizeof s->ai_item.name));
    combat_message(g_sprintf_buf, COLOR_MESSAGE);
    if (g_prefs.sound != 0) {
        mel_sound_play(SOUND_CAST, SOUND_VOLUME, SOUND_PAN);
    }
    CHARACTER *t = figure_member_read(s, target, 0);
    item_effects_apply(c, t, target, &s->ai_item, s->active_pos, 0);
    mem_free(t, NULL);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
