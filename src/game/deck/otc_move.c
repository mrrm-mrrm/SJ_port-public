// [DR-1.0.1 #308] game/deck's movement and the members' records (TA-1.0.1.10 §4.1, §4.2, §4.6,
// §4.11, AD-4, AD-9, AD-12; GD-1.0.1 RL-1, RL-4, PD-59; coding plan CP_308 D-1 to D-9): the
// adjacency test, the eight step checks and moves, the cell's entry (doors and stairs), the
// members' reads and writes through C4's character codec, the active combatant's read and the
// turn's start (SJ_decomp src/otc/CODE_04E2.c; docs/game/otc-fight.md "A turn, part 1: the active
// figure", "Movement", "Doors", "Our deck is never reached", "Quirks (part 1)"), as the original
// in its order, and the port-only deck_member_write_merged (AD-9), untraced. [DR-1.0.1 #310]
// combat_active_read gains GD-1.0.1 PD-88's block (TA-1.0.1.10 §4.6; coding plan CP_310 D-9).
// [DR-1.0.1 #313] combat_turn_begin's comment follows the ported combat_weapon_get (coding plan
// CP_313 D-11); no logic changes.
#include "game/deck/deck.h"
#include "deck_internal.h"

#include "audio/audio.h"
#include "engine/draw/draw.h"
#include "engine/files/files.h"
#include "engine/gui/gui.h"
#include "engine/mem/mem.h"
#include "engine/proc/proc.h"
#include "engine/trace/trace.h"
#include "game/shared/shared.h"
#include "game/world/world.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// [DR-1.0.1 #308] memcpy, memcmp and memchr are bounded here; the analyzer asks for Annex K's _s
// forms, which are not portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// [DR-1.0.1 #308] The original's constants (CP_308 C-2): the phases, the sounds, the undo button,
// the cell flags, the conditions, the item flags, the error code, the view's rows and columns, the
// crew files' offsets.
enum {
    PHASE_FIRST_ROUND = 1,
    PHASE_WALK = 0x32,
    SOUND_STEP = 10,
    SOUND_DOOR = 0x25,
    SOUND_VOLUME = 6000,
    SOUND_PAN = 6001,
    BTN_UNDO = 0x1E,
    F_BLOCKS = 0x01,
    F_DOOR = 0x02,
    F_STAIRS = 0x08,
    F_LOCKED = 0x10,
    F_OPEN = 0x20,
    COND_HASTE = 0x1D,
    COND_SLOW = 0x30,
    ITEM_IDENTIFIED = 0x01,
    ITEM_READIED = 0x40,
    USE_MISSILE = 0x01,
    ERROR_ACTIVE_FILE = 0x65F,
    VIEW_ROWS_LAST = 5,
    VIEW_COLS_LAST = 6,
    FACINGS = 4,
    OPCREW_COUNT_WORD = 2,
    CONDITIONS = 10
};

// [DR-1.0.1 #308] OTC DGROUP 01A2, 01AB and 01B5: the records' blocks and the unready weapon
// (src/otc/CODE_04E2.c).
static const char str_get_char[] = "get char";
static const char str_curr_char[] = "curr char";
static const char str_not_readied[] = "NOT READIED";

// ------------------------------------------------------------------------------ the adjacency

// [DR-1.0.1 #308] A living figure of another side than side at (x, y) on the active figure's level,
// the shown level and the shown deck: adjacent_x/_y the cell and 1 at the first, else 0.
static int16_t enemy_at(OtcState *s, uint8_t side, int16_t x, int16_t y)
{
    for (int16_t i = 0; i < s->figure_count; i++) {
        const FIGURE *f = &s->figures[i];
        if (f->alive != 0 && f->pos.level == s->active_pos->level && f->side != side &&
            f->pos.level == s->level && f->pos.deck == s->deck && f->pos.x == x && f->pos.y == y) {
            s->adjacent_x = x;
            s->adjacent_y = y;
            return 1;
        }
    }
    return 0;
}

// [DR-1.0.1 #308] The cell (x, y) of map through the accessor, the index in 32 bits (TA-1.0.1.10
// §4.4).
static OML_CELL *cell_at(const OML_LEVEL *map, int16_t x, int16_t y, const char *fn)
{
    return deck_oml_cell(map, (int32_t)x + (int32_t)y * map->h.width, fn);
}

// [DR-1.0.1 #308] 1 when an enemy stands next to the active figure in its area: the cell it faces
// (facing 0 up, 1 down, 2 left, 3 right, above 3 its own cell) first; else the 3 x 3 cells around
// it row by row, each of its area scanned, a match ending that cell's scan only, so adjacent_x/_y
// hold the last match (CP_308 C-2, C-3, D-7). Original: OTC combat_enemy_adjacent (CODE_04E2:0156)
int16_t combat_enemy_adjacent(OtcState *s)
{
    SJ_TRACE_FN();
    const char *fn = "combat_enemy_adjacent";
    uint8_t side = s->figures[s->init_order[s->order_pos].figure].side;
    const FIGURE_POS *a = s->active_pos;
    int16_t x = a->x;
    int16_t y = a->y;
    uint8_t area = cell_at(s->map, x, y, fn)->area;
    if (a->facing < FACINGS) {
        switch (a->facing) {
        case 0:
            y = (int16_t)(y - 1);
            break;
        case 1:
            y = (int16_t)(y + 1);
            break;
        case 2:
            x = (int16_t)(x - 1);
            break;
        default:
            x = (int16_t)(x + 1);
            break;
        }
    }
    int16_t found = 0;
    if (cell_at(s->map, x, y, fn)->area == area) {
        found = enemy_at(s, side, x, y);
    }
    if (found == 0) {
        x = (int16_t)(a->x - 1);
        y = (int16_t)(a->y - 1);
        for (int row = 0; row < 3; row++) {
            for (int col = 0; col < 3; col++) {
                if (cell_at(s->map, x, y, fn)->area == area && enemy_at(s, side, x, y) != 0) {
                    found = 1;
                }
                x = (int16_t)(x + 1);
            }
            x = (int16_t)(x - 3);
            y = (int16_t)(y + 1);
        }
    }
    return found;
}

// ------------------------------------------------------------------------------ the step checks

// [DR-1.0.1 #308] The target (x + dx, y + dy) of a step whose guards passed (CP_308 C-2, D-2): 1
// when the cell blocks or a locked door's box does not open it (the box gets the 16-bit index); in
// a fight (phase below 32h) another living figure but the order's on the figure's level at the cell
// (the deck not compared): 1 on the order's figure's side, else 2 with target_x for a step across,
// target_y for a step along. A diagonal moves pos to the target for the scan and back on every
// exit, as the original. Then phase 1, read after the box, costs a move: 1 with none left. Else 0.
static int16_t step_target(FIGURE_POS *pos, int16_t dx, int16_t dy, const char *fn)
{
    const OML_LEVEL *map = g_otc.map;
    int32_t index =
        (int32_t)(int16_t)(pos->x + dx) + (int32_t)(int16_t)(pos->y + dy) * map->h.width;
    const OML_CELL *cell = deck_oml_cell(map, index, fn);
    if ((cell->flags & F_BLOCKS) != 0) {
        return 1;
    }
    if ((cell->flags & F_DOOR) != 0 && (cell->flags & F_OPEN) == 0 &&
        (cell->flags & F_LOCKED) != 0 && door_locked_dialog((int16_t)index) == 0) {
        return 1;
    }
    if (g_otc.phase < PHASE_WALK) {
        bool diagonal = dx != 0 && dy != 0;
        if (diagonal) {
            pos->x = (int16_t)(pos->x + dx);
            pos->y = (int16_t)(pos->y + dy);
        }
        int16_t tx = diagonal ? pos->x : (int16_t)(pos->x + dx);
        int16_t ty = diagonal ? pos->y : (int16_t)(pos->y + dy);
        uint16_t me = g_otc.init_order[g_otc.order_pos].figure;
        for (int16_t i = 0; i < g_otc.figure_count; i++) {
            const FIGURE *f = &g_otc.figures[i];
            if ((uint16_t)i == me || f->alive == 0 || f->pos.level != pos->level ||
                f->pos.x != tx || f->pos.y != ty) {
                continue;
            }
            if (diagonal) {
                pos->x = (int16_t)(pos->x - dx);
                pos->y = (int16_t)(pos->y - dy);
            }
            if (g_otc.figures[me].side == f->side) {
                return 1;
            }
            if (dx != 0) {
                g_otc.target_x = (int16_t)(pos->x + dx);
            }
            if (dy != 0) {
                g_otc.target_y = (int16_t)(pos->y + dy);
            }
            return 2;
        }
        if (diagonal) {
            pos->x = (int16_t)(pos->x - dx);
            pos->y = (int16_t)(pos->y - dy);
        }
    }
    if (g_otc.phase == PHASE_FIRST_ROUND) {
        if (g_otc.moves == 0) {
            return 1;
        }
        g_otc.moves = (int16_t)(g_otc.moves - 1);
    }
    return 0;
}

// [DR-1.0.1 #308] width - margin, the guards' limit on both axes (the map's width, not its height:
// GD-1.0.1 RL-1).
static int16_t guard_limit(void) { return (int16_t)(g_otc.map->h.width - g_otc.margin); }

// [DR-1.0.1 #308] May the figure step up and right? Facing 0; 1 at y <= margin or width - margin <=
// x + 1; else the target's tests. Original: OTC figure_step_check_ne (CODE_04E2:10D2)
int16_t figure_step_check_ne(FIGURE_POS *pos)
{
    SJ_TRACE_FN();
    pos->facing = 0;
    if (pos->y <= g_otc.margin || guard_limit() <= (int16_t)(pos->x + 1)) {
        return 1;
    }
    return step_target(pos, 1, -1, "figure_step_check_ne");
}

// [DR-1.0.1 #308] Up and left: facing 0; 1 at y <= margin or x <= margin. Original: OTC
// figure_step_check_nw (CODE_04E2:130E)
int16_t figure_step_check_nw(FIGURE_POS *pos)
{
    SJ_TRACE_FN();
    pos->facing = 0;
    if (pos->y <= g_otc.margin || pos->x <= g_otc.margin) {
        return 1;
    }
    return step_target(pos, -1, -1, "figure_step_check_nw");
}

// [DR-1.0.1 #308] Down and right: facing 1; 1 at width - margin <= y + height or <= x + width.
// Original: OTC figure_step_check_se (CODE_04E2:153D)
int16_t figure_step_check_se(FIGURE_POS *pos)
{
    SJ_TRACE_FN();
    pos->facing = 1;
    if (guard_limit() <= (int16_t)(pos->y + pos->height) ||
        guard_limit() <= (int16_t)(pos->x + pos->width)) {
        return 1;
    }
    return step_target(pos, 1, 1, "figure_step_check_se");
}

// [DR-1.0.1 #308] Down and left: facing 1; 1 at width - margin <= y + height or x <= margin.
// Original: OTC figure_step_check_sw (CODE_04E2:1792)
int16_t figure_step_check_sw(FIGURE_POS *pos)
{
    SJ_TRACE_FN();
    pos->facing = 1;
    if (guard_limit() <= (int16_t)(pos->y + pos->height) || pos->x <= g_otc.margin) {
        return 1;
    }
    return step_target(pos, -1, 1, "figure_step_check_sw");
}

// [DR-1.0.1 #308] Up: facing 0; 1 at y <= margin. Original: OTC figure_step_check_n
// (CODE_04E2:19D4)
int16_t figure_step_check_n(FIGURE_POS *pos)
{
    SJ_TRACE_FN();
    pos->facing = 0;
    if (pos->y <= g_otc.margin) {
        return 1;
    }
    return step_target(pos, 0, -1, "figure_step_check_n");
}

// [DR-1.0.1 #308] Down: facing 1; 1 at width - margin <= y + 1. Original: OTC figure_step_check_s
// (CODE_04E2:1BC8)
int16_t figure_step_check_s(FIGURE_POS *pos)
{
    SJ_TRACE_FN();
    pos->facing = 1;
    if (guard_limit() <= (int16_t)(pos->y + 1)) {
        return 1;
    }
    return step_target(pos, 0, 1, "figure_step_check_s");
}

// [DR-1.0.1 #308] Left: facing 2; 1 at x <= margin. Original: OTC figure_step_check_w
// (CODE_04E2:1DC9)
int16_t figure_step_check_w(FIGURE_POS *pos)
{
    SJ_TRACE_FN();
    pos->facing = 2;
    if (pos->x <= g_otc.margin) {
        return 1;
    }
    return step_target(pos, -1, 0, "figure_step_check_w");
}

// [DR-1.0.1 #308] Right: facing 3; 1 at width - margin <= x + 1. Original: OTC figure_step_check_e
// (CODE_04E2:1FBD)
int16_t figure_step_check_e(FIGURE_POS *pos)
{
    SJ_TRACE_FN();
    pos->facing = 3;
    if (guard_limit() <= (int16_t)(pos->x + 1)) {
        return 1;
    }
    return step_target(pos, 1, 0, "figure_step_check_e");
}

// ------------------------------------------------------------------------------ the moves

// [DR-1.0.1 #308] The sound with the sound on (C12's mel_sound_play).
static void move_sound(uint8_t sound)
{
    if (g_prefs.sound != 0) {
        mel_sound_play(sound, SOUND_VOLUME, SOUND_PAN);
    }
}

// [DR-1.0.1 #308] The view's step with the figure (CP_308 C-2, D-3): the row or column while inside
// the margin, else the view cell scrolls a row or a column, with no clamp to the scroll limits.
static void view_up(void)
{
    if (g_otc.view_row > g_otc.margin) {
        g_otc.view_row = (int16_t)(g_otc.view_row - 1);
    } else {
        g_otc.view_cell = (int16_t)(g_otc.view_cell - g_otc.map->h.width);
    }
}

static void view_down(void)
{
    if (g_otc.view_row < VIEW_ROWS_LAST - g_otc.margin) {
        g_otc.view_row = (int16_t)(g_otc.view_row + 1);
    } else {
        g_otc.view_cell = (int16_t)(g_otc.view_cell + g_otc.map->h.width);
    }
}

static void view_left(void)
{
    if (g_otc.view_col > g_otc.margin) {
        g_otc.view_col = (int16_t)(g_otc.view_col - 1);
    } else {
        g_otc.view_cell = (int16_t)(g_otc.view_cell - 1);
    }
}

static void view_right(void)
{
    if (g_otc.view_col < VIEW_COLS_LAST - g_otc.margin) {
        g_otc.view_col = (int16_t)(g_otc.view_col + 1);
    } else {
        g_otc.view_cell = (int16_t)(g_otc.view_cell + 1);
    }
}

// [DR-1.0.1 #308] One cell up after figure_step_check_n: sound 10, the view, y - 1, the cell's
// entry. Original: OTC figure_move_n (CODE_04E2:2852)
void figure_move_n(FIGURE_POS *pos)
{
    SJ_TRACE_FN();
    move_sound(SOUND_STEP);
    view_up();
    pos->y = (int16_t)(pos->y - 1);
    figure_cell_enter(pos);
}

// [DR-1.0.1 #308] One cell down. Original: OTC figure_move_s (CODE_04E2:28A1)
void figure_move_s(FIGURE_POS *pos)
{
    SJ_TRACE_FN();
    move_sound(SOUND_STEP);
    view_down();
    pos->y = (int16_t)(pos->y + 1);
    figure_cell_enter(pos);
}

// [DR-1.0.1 #308] One cell left. Original: OTC figure_move_w (CODE_04E2:28F4)
void figure_move_w(FIGURE_POS *pos)
{
    SJ_TRACE_FN();
    move_sound(SOUND_STEP);
    view_left();
    pos->x = (int16_t)(pos->x - 1);
    figure_cell_enter(pos);
}

// [DR-1.0.1 #308] One cell right. Original: OTC figure_move_e (CODE_04E2:2939)
void figure_move_e(FIGURE_POS *pos)
{
    SJ_TRACE_FN();
    move_sound(SOUND_STEP);
    view_right();
    pos->x = (int16_t)(pos->x + 1);
    figure_cell_enter(pos);
}

// [DR-1.0.1 #308] Up and right: the column, then the row. Original: OTC figure_move_ne
// (CODE_04E2:2982)
void figure_move_ne(FIGURE_POS *pos)
{
    SJ_TRACE_FN();
    move_sound(SOUND_STEP);
    view_right();
    view_up();
    pos->x = (int16_t)(pos->x + 1);
    pos->y = (int16_t)(pos->y - 1);
    figure_cell_enter(pos);
}

// [DR-1.0.1 #308] Up and left: the row, then the column. Original: OTC figure_move_nw
// (CODE_04E2:29EF)
void figure_move_nw(FIGURE_POS *pos)
{
    SJ_TRACE_FN();
    move_sound(SOUND_STEP);
    view_up();
    view_left();
    pos->x = (int16_t)(pos->x - 1);
    pos->y = (int16_t)(pos->y - 1);
    figure_cell_enter(pos);
}

// [DR-1.0.1 #308] Down and right: the row, then the column. Original: OTC figure_move_se
// (CODE_04E2:2A58)
void figure_move_se(FIGURE_POS *pos)
{
    SJ_TRACE_FN();
    move_sound(SOUND_STEP);
    view_down();
    view_right();
    pos->x = (int16_t)(pos->x + 1);
    pos->y = (int16_t)(pos->y + 1);
    figure_cell_enter(pos);
}

// [DR-1.0.1 #308] Down and left: the row, then the column. Original: OTC figure_move_sw
// (CODE_04E2:2AC9)
void figure_move_sw(FIGURE_POS *pos)
{
    SJ_TRACE_FN();
    move_sound(SOUND_STEP);
    view_down();
    view_left();
    pos->x = (int16_t)(pos->x - 1);
    pos->y = (int16_t)(pos->y + 1);
    figure_cell_enter(pos);
}

// [DR-1.0.1 #308] After a move (CP_308 C-2, D-4): stairs (8) take the shown level + 1 with 20h,
// else - 1, into pos->level, read it from the shown deck's map (deck 0 the enemy's, else ours: kept
// as code, GD-1.0.1 RL-4) and follow the view; a closed door (2 without 20h) in a fight disables
// UNDO and moves the undo point here (undo_deck untouched), then opens (20h) with sound 37 and a
// mouse_show that a walk leaves unpaired (GD-1.0.1 RL-1). Original: OTC figure_cell_enter
// (CODE_04E2:2707)
void figure_cell_enter(FIGURE_POS *pos)
{
    SJ_TRACE_FN();
    OML_CELL *cell = cell_at(g_otc.map, pos->x, pos->y, "figure_cell_enter");
    if ((cell->flags & F_STAIRS) != 0) {
        if ((cell->flags & F_OPEN) != 0) {
            g_otc.level = (int16_t)(g_otc.level + 1);
        } else {
            g_otc.level = (int16_t)(g_otc.level - 1);
        }
        pos->level = g_otc.level;
        (void)oml_level_read(&g_otc, g_otc.deck, g_otc.level, g_otc.map);
        combat_view_follow(pos);
        return;
    }
    if ((cell->flags & F_DOOR) == 0 || (cell->flags & F_OPEN) != 0) {
        return;
    }
    if (g_otc.phase < PHASE_WALK) {
        mouse_hide();
        gui_button_disable(g_otc.main_buttons, BTN_UNDO);
        gui_start_anims(g_otc.main_buttons);
        g_otc.undo_moves = g_otc.moves;
        g_otc.undo_x = g_otc.active_pos->x;
        g_otc.undo_y = g_otc.active_pos->y;
        g_otc.undo_level = g_otc.active_pos->level;
    }
    cell->flags = (uint8_t)(cell->flags | F_OPEN);
    move_sound(SOUND_DOOR);
    mouse_show();
}

// ------------------------------------------------------------------------------ the records

// [DR-1.0.1 #308] The figure's crew file: BOARD.CRW at 0 for side 0, else OPCREW.CRW after its
// count word.
static FILEOBJ *member_file(const OtcState *s, const FIGURE *fig, int32_t *offset)
{
    if (fig->side == 0) {
        *offset = 0;
        return s->board_file;
    }
    *offset = OPCREW_COUNT_WORD;
    return s->opcrew_file;
}

// [DR-1.0.1 #308] The position of record first + member, the sum a 16-bit word sign-extended, in 32
// bits (record 126 on lies past 64 KB).
static int32_t member_position(const FIGURE *fig, int16_t member, int32_t offset)
{
    return (int32_t)(int16_t)(fig->first + member) * CHARACTER_SIZE + offset;
}

// [DR-1.0.1 #308] A block "get char" (FATAL_PORT when NULL: AD-12 (a)) with record first + member
// of the figure's crew file through the codec, a short read leaving zeros (CP_308 D-5); the caller
// frees it. Original: OTC figure_member_read (CODE_04E2:233A)
CHARACTER *figure_member_read(const OtcState *s, FIGURE *fig, int16_t member)
{
    SJ_TRACE_FN();
    CHARACTER *c = mem_alloc(str_get_char, sizeof(CHARACTER));
    if (c == NULL) {
        proc_fatal(FATAL_PORT, 0, "figure_member_read");
    }
    int32_t offset = 0;
    FILEOBJ *f = member_file(s, fig, &offset);
    uint8_t rec[CHARACTER_SIZE];
    memset(rec, 0, sizeof rec);
    (void)file_seek(f, member_position(fig, member, offset), 0);
    (void)file_read(f, rec, CHARACTER_SIZE);
    world_character_read(rec, c);
    return c;
}

// [DR-1.0.1 #308] c through the codec as record first + member of the figure's crew file. Original:
// OTC figure_member_write (CODE_04E2:23EA)
void figure_member_write(const OtcState *s, CHARACTER *c, FIGURE *fig, int16_t member)
{
    SJ_TRACE_FN();
    uint8_t rec[CHARACTER_SIZE];
    world_character_write(c, rec);
    int32_t offset = 0;
    FILEOBJ *f = member_file(s, fig, &offset);
    (void)file_seek(f, member_position(fig, member, offset), 0);
    (void)file_write(f, rec, CHARACTER_SIZE);
}

// [DR-1.0.1 #308] One field of the merge (AD-9; CP_308 D-5): mine's where mine differs from base.
#define MERGE_FIELD(m)                                                                             \
    do {                                                                                           \
        if (memcmp(&mine->m, &base->m, sizeof mine->m) != 0) {                                     \
            memcpy(&out->m, &mine->m, sizeof mine->m);                                             \
        }                                                                                          \
    } while (0)
// [DR-1.0.1 #308] Each element of an array member.
#define MERGE_ARRAY(m)                                                                             \
    do {                                                                                           \
        for (size_t k_ = 0; k_ < sizeof mine->m / sizeof mine->m[0]; k_++) {                       \
            MERGE_FIELD(m[k_]);                                                                    \
        }                                                                                          \
    } while (0)

// [DR-1.0.1 #308] The fields in world.h's order, each scalar member, each array element, each
// member of hit_dice and of each attack, name and next whole; the conditions apart.
static void merge_fields(CHARACTER *out, const CHARACTER *mine, const CHARACTER *base)
{
    MERGE_FIELD(id);
    MERGE_FIELD(fixed_hp);
    MERGE_FIELD(creature_bits);
    MERGE_FIELD(foe_bits);
    MERGE_FIELD(hp);
    MERGE_FIELD(hp_max);
    MERGE_FIELD(hp_copy);
    MERGE_ARRAY(unknown_0e);
    MERGE_FIELD(identify_used);
    MERGE_ARRAY(unknown_12);
    MERGE_FIELD(xp);
    MERGE_ARRAY(unknown_22);
    MERGE_FIELD(xp_copy);
    MERGE_ARRAY(unknown_3e);
    MERGE_FIELD(gold);
    MERGE_FIELD(xp_value);
    MERGE_FIELD(immunity);
    MERGE_FIELD(resistance);
    MERGE_ARRAY(item_ids);
    MERGE_FIELD(thac0);
    MERGE_FIELD(hit_dice.sides);
    MERGE_FIELD(hit_dice.count);
    MERGE_FIELD(hit_dice.bonus);
    MERGE_FIELD(pad_9b);
    for (size_t j = 0; j < sizeof mine->attacks / sizeof mine->attacks[0]; j++) {
        MERGE_FIELD(attacks[j].damage.sides);
        MERGE_FIELD(attacks[j].damage.count);
        MERGE_FIELD(attacks[j].damage.bonus);
        MERGE_FIELD(attacks[j].pad_3);
        MERGE_FIELD(attacks[j].flags_a);
        MERGE_FIELD(attacks[j].flags_b);
        MERGE_FIELD(attacks[j].flags_c);
        MERGE_ARRAY(attacks[j].unknown_a);
        MERGE_FIELD(attacks[j].chance);
        MERGE_FIELD(attacks[j].unknown_d);
    }
    MERGE_ARRAY(unknown_c6);
    MERGE_FIELD(next);
    MERGE_FIELD(name);
    MERGE_FIELD(race);
    MERGE_FIELD(gender);
    MERGE_ARRAY(abilities);
    MERGE_ARRAY(unknown_14e);
    MERGE_ARRAY(abilities2);
    MERGE_ARRAY(unknown_156);
    MERGE_ARRAY(abilities3);
    MERGE_ARRAY(unknown_15e);
    MERGE_FIELD(class_bits);
    MERGE_ARRAY(unknown_161);
    MERGE_FIELD(alignment);
    MERGE_FIELD(unknown_168);
    MERGE_FIELD(move_mode);
    MERGE_ARRAY(unknown_16a);
    MERGE_FIELD(move);
    MERGE_FIELD(move_alt);
    MERGE_ARRAY(unknown_16e);
    MERGE_FIELD(small);
    MERGE_FIELD(ac_bonus);
    MERGE_FIELD(unknown_172);
    MERGE_FIELD(prestige);
    MERGE_ARRAY(unknown_174);
    MERGE_FIELD(magic_resistance);
    MERGE_FIELD(hit_plus_needed);
    MERGE_ARRAY(save_bonus);
    MERGE_FIELD(level);
    MERGE_ARRAY(unknown_181);
    MERGE_FIELD(spell_lock);
    MERGE_ARRAY(mage_memorized);
    MERGE_ARRAY(cleric_memorized);
    MERGE_ARRAY(mage_spellbook);
    MERGE_ARRAY(cleric_spells);
    MERGE_FIELD(ai);
    MERGE_FIELD(attack_count);
    MERGE_FIELD(icon);
    MERGE_FIELD(unknown_208);
    MERGE_ARRAY(exc_str);
}

#undef MERGE_ARRAY
#undef MERGE_FIELD

// [DR-1.0.1 #308] The first slot holding code, or -1.
static int condition_slot(const CONDITION *slots, uint8_t code)
{
    for (int i = 0; i < CONDITIONS; i++) {
        if (slots[i].code == code) {
            return i;
        }
    }
    return -1;
}

// [DR-1.0.1 #308] The conditions (CP_308 D-5): theirs' when mine's equal base's; mine's exactly
// when theirs' equal base's; else by code on theirs' (out's): (i) a code of base's that mine lacks
// clears out's first slot with it (char_condition_clear's rule: the code only); (ii) a code of
// base's whose duration mine changed gives out's first slot with it mine's duration, nothing when
// theirs dropped it; (iii) a code mine added that out lacks goes into out's first slot of code 0
// with mine's duration, dropped when none is free (char_condition_add's rule).
static void merge_conditions(CHARACTER *out, const CHARACTER *mine, const CHARACTER *base,
                             const CHARACTER *theirs)
{
    if (memcmp(mine->conditions, base->conditions, sizeof mine->conditions) == 0) {
        return;
    }
    if (memcmp(theirs->conditions, base->conditions, sizeof theirs->conditions) == 0) {
        memcpy(out->conditions, mine->conditions, sizeof out->conditions);
        return;
    }
    for (int k = 0; k < CONDITIONS; k++) {
        uint8_t code = base->conditions[k].code;
        if (code != 0 && condition_slot(mine->conditions, code) < 0) {
            int j = condition_slot(out->conditions, code);
            if (j >= 0) {
                out->conditions[j].code = 0;
            }
        }
    }
    for (int k = 0; k < CONDITIONS; k++) {
        uint8_t code = base->conditions[k].code;
        int m = condition_slot(mine->conditions, code);
        if (code == 0 || condition_slot(base->conditions, code) != k || m < 0 ||
            mine->conditions[m].duration == base->conditions[k].duration) {
            continue;
        }
        int j = condition_slot(out->conditions, code);
        if (j >= 0) {
            out->conditions[j].duration = mine->conditions[m].duration;
        }
    }
    for (int k = 0; k < CONDITIONS; k++) {
        uint8_t code = mine->conditions[k].code;
        if (code == 0 || condition_slot(base->conditions, code) >= 0 ||
            condition_slot(out->conditions, code) >= 0) {
            continue;
        }
        int j = condition_slot(out->conditions, 0);
        if (j >= 0) {
            out->conditions[j].code = code;
            out->conditions[j].duration = mine->conditions[k].duration;
        }
    }
}

// [DR-1.0.1 #308] Port-only (TA-1.0.1.10 AD-9; CP_308 C-6, D-5), untraced: figure_member_write of c
// merged against base. Theirs is the member's record now, read over base's encoding after the same
// seek; a nonzero seek result, a short read or a NULL file leaves theirs equal to base. Each field
// is mine's where mine differs from base, else theirs'; the conditions as merge_conditions. The
// result goes through figure_member_write, the original's call at its place; with base active_base,
// active_base then takes c.
void deck_member_write_merged(OtcState *s, const CHARACTER *c, const CHARACTER *base, FIGURE *fig,
                              int16_t member)
{
    CHARACTER theirs = *base;
    int32_t offset = 0;
    FILEOBJ *f = member_file(s, fig, &offset);
    uint8_t rec[CHARACTER_SIZE];
    world_character_write(base, rec);
    if (f != NULL && file_seek(f, member_position(fig, member, offset), 0) == 0 &&
        file_read(f, rec, CHARACTER_SIZE) == CHARACTER_SIZE) {
        world_character_read(rec, &theirs);
    }
    CHARACTER out = theirs;
    merge_fields(&out, c, base);
    merge_conditions(&out, c, base, &theirs);
    figure_member_write(s, &out, fig, member);
    if (base == &s->active_base) {
        s->active_base = *c;
    }
}

// [DR-1.0.1 #310] Port-only (GD-1.0.1 PD-88; TA-1.0.1.10 §4.6; coding plan CP_310 D-9),
// untraced: c is one of g_party.crew's 10 records, the walker's of a walk, compared for equality
// only.
static bool deck_party_record(const CHARACTER *c)
{
    for (size_t i = 0; i < sizeof g_party.crew / sizeof g_party.crew[0]; i++) {
        if (c == &g_party.crew[i]) {
            return true;
        }
    }
    return false;
}

// [DR-1.0.1 #308] The figure's first member (record first) into active, a block "curr char" made
// once and stored before the file's test; no file is error_exit(65Fh); a NULL block FATAL_PORT
// (AD-12 (a)). The record is read over the block's own encoding, so a short read keeps the earlier
// member's bytes; active_base then takes it (AD-9). Returns 0. [DR-1.0.1 #310] GD-1.0.1 PD-88's
// block (CP_310 D-9): an active that is a g_party.crew record (a fight resumed after a walk's
// round) is not read over; a block is made for it as for NULL, so the walker's party record stays
// unwritten. Original: OTC combat_active_read (CODE_04E2:2479)
int16_t combat_active_read(OtcState *s, FIGURE *fig)
{
    SJ_TRACE_FN();
    CHARACTER *c = s->active;
    if (c == NULL || deck_party_record(c)) { // [DR-1.0.1 #310]
        c = mem_alloc(str_curr_char, sizeof(CHARACTER));
    }
    s->active = c;
    int32_t offset = 0;
    FILEOBJ *f = member_file(s, fig, &offset);
    if (f == NULL) {
        error_exit(ERROR_ACTIVE_FILE);
    }
    if (c == NULL) {
        proc_fatal(FATAL_PORT, 0, "combat_active_read");
    }
    uint8_t rec[CHARACTER_SIZE];
    world_character_write(c, rec);
    (void)file_seek(f, (int32_t)((uint32_t)fig->first * CHARACTER_SIZE + (uint32_t)offset), 0);
    (void)file_read(f, rec, CHARACTER_SIZE);
    world_character_read(rec, c);
    s->active_base = *c;
    return 0;
}

// [DR-1.0.1 #308] strcpy of the item's name into weapon_name; a name with no NUL in its 31 bytes
// would copy past the field: FATAL_PORT "combat_turn_begin" before the copy (AD-12 (c); CP_308
// C-4).
static void weapon_name_set(const char *name, size_t size)
{
    const char *nul = memchr(name, 0, size);
    if (nul == NULL) {
        proc_fatal(FATAL_PORT, 0, "combat_turn_begin");
    }
    memcpy(g_otc.weapon_name, name, (size_t)(nul - name) + 1);
}

// [DR-1.0.1 #308] The order's current figure becomes the active one (CP_308 C-2, D-6): the undo
// point its position, active_pos, its first member read; moves its move, doubled when hasted (1Dh),
// else halved, at least 1, when slowed (30h); the readied weapon's name and missile bit, or "NOT
// READIED" for an unreadied weapon of a player's combatant; its level read when its deck or level
// is not the shown one; the view followed. [DR-1.0.1 #313] combat_weapon_get fills the item: a
// computer's combatant without a melee weapon shows "HAND" (coding plan CP_313 D-11). Original:
// OTC combat_turn_begin (CODE_04E2:2540)
void combat_turn_begin(void)
{
    SJ_TRACE_FN();
    FIGURE *fig = &g_otc.figures[g_otc.init_order[g_otc.order_pos].figure];
    g_otc.undo_x = fig->pos.x;
    g_otc.undo_y = fig->pos.y;
    g_otc.undo_level = fig->pos.level;
    g_otc.undo_deck = fig->pos.deck;
    g_otc.active_pos = &fig->pos;
    (void)combat_active_read(&g_otc, fig);
    CHARACTER *a = g_otc.active;
    g_otc.moves = a->move;
    if (char_has_condition(a, COND_HASTE) != 0) {
        g_otc.moves = (int16_t)(g_otc.moves * 2);
    } else if (char_has_condition(a, COND_SLOW) != 0) {
        g_otc.moves = (int16_t)(g_otc.moves / 2);
        if (g_otc.moves < 1) {
            g_otc.moves = 1;
        }
    }
    g_otc.undo_moves = g_otc.moves;
    ITEM item;
    memset(&item, 0, sizeof item);
    COMBAT_ITEM *slot = NULL;
    (void)combat_weapon_get(fig, a, &item, &slot, 0);
    if ((item.flags & ITEM_READIED) == 0 && g_otc.active->ai == 0) {
        g_otc.weapon_missile = 0;
        memcpy(g_otc.weapon_name, str_not_readied, sizeof str_not_readied);
    } else {
        if ((item.flags & ITEM_IDENTIFIED) != 0) {
            weapon_name_set(item.name, sizeof item.name);
        } else {
            weapon_name_set(item.generic_name, sizeof item.generic_name);
        }
        g_otc.weapon_missile = (item.use & USE_MISSILE) != 0 ? 1 : 0;
    }
    const FIGURE_POS *p = g_otc.active_pos;
    if (p->level != g_otc.level || p->deck != g_otc.deck) {
        g_otc.level = p->level;
        g_otc.deck = p->deck;
        (void)oml_level_read(&g_otc, g_otc.deck, g_otc.level, g_otc.map);
    }
    combat_view_follow(g_otc.active_pos);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
