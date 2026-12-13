// [DR-1.0.1 #309] [DR-1.0.1 #313] [DR-1.0.1 #320] game/deck's turn and loop (TA-1.0.1.10 §4.1,
// §4.2, §4.6, §4.11, AD-4, AD-12, AD-13, AD-22; GD-1.0.1 RL-1, RL-5, RL-6, PD-15, PD-32; coding
// plan CP_309 D-1 to D-9; #320: phase 4's wait ends at the wrap, coding plan CP_320 D-9): the
// initiative order and its roll, the turn-start clouds and the disabling conditions, the confused
// stumble, the next turn, the guards' reaction and combat_loop, the fight's loop (SJ_decomp
// src/otc/CODE_04E2.c; docs/game/otc-fight.md "The loop and the phases (P5.62)", "A turn, part 2",
// "Quirks (part 2)"), as the original in its order, with the tables and strings they read.
#include "game/deck/deck.h"
#include "deck_internal.h"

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
#include <stdio.h>
#include <string.h>

// [DR-1.0.1 #309] snprintf and memchr are bounded here; the analyzer asks for Annex K's _s forms,
// which are not portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// [DR-1.0.1 #309] The original's constants (CP_309 C-2, D-1): the phases, the conditions, the
// creature bits, the save's arguments, the gas's levels and targets, the figure and cell flags, the
// colours, the buttons, the panels' groups, the event types, the stumble's bounds and its armour.
enum {
    PHASE_ROUND = 0,
    PHASE_TURN = 1,
    PHASE_DONE = 3,
    PHASE_PAUSE = 4,
    PHASE_NEXT = 5,
    PHASE_ROUND_END = 6,
    PHASE_FIGHT_LAST = 0x31,
    PHASE_WALK = 0x32,
    PHASE_WALK_ROUND = 0x33,
    COND_AFRAID = 0x08,
    COND_CONFUSED = 0x0D,
    COND_HASTE = 0x1D,
    COND_SLOW = 0x30,
    COND_STUMBLE = 0x34,
    COND_CLOUD = 0x39,
    COND_GAS = 0x3A,
    COND_HAMMER = 0x3D,
    CREATURE_CLOUD_IMMUNE = 0x400,
    CREATURE_UNDEAD = 0x200,
    SAVE_CATEGORY = 4,
    SAVE_KIND = 6,
    SAVE_SPELL_LEVEL = 2,
    GAS_LEVEL_IMMUNE = 6,
    GAS_LEVEL_LOW = 4,
    GAS_TARGET_LOW = 22,
    GAS_TARGET_BONUS = 4,
    HP_SLAIN = -10,
    FIG_GUARDING = 0x04,
    FIG_GUARD_ATTACKED = 0x08,
    CELL_VISIBLE = 0x04,
    COLOR_GAS = 0x04,
    COLOR_MESSAGE = 0x0F,
    COLOR_BOX = 0xB0,
    GUI_LIGHT = 0xB0,
    GUI_FACE = 0xB7,
    GUI_DARK = 0xBF,
    GUI_LIGHT_OTC = 0x30,
    GUI_FACE_OTC = 0x34,
    GUI_DARK_OTC = 0x3D,
    BTN_ATTACK = 0x14,
    BTN_UNDO = 0x1E,
    BTN_DELAY = 0x1F,
    GROUP_MAIN = 100,
    GROUP_TARGET = 0x66,
    GROUP_WALK = 0x67,
    EV_CLICK = 3,
    EV_KEY = 6,
    STEPPED = 7,
    STUMBLE_TRIES = 48,
    STUMBLE_PICKS = 8,
    STUMBLE_FALLBACK = 99,
    STUMBLE_AC = 0x32,
    CONFUSED_ACTS = 50,
    AFRAID_ACTS = 25
};

// [DR-1.0.1 #309] init_order_sort hands brand_qsort the original's 3-byte entries.
_Static_assert(sizeof(COMBAT_ORDER) == 3, "CP_309 D-2: a COMBAT_ORDER is 3 bytes");

// [DR-1.0.1 #309] OTC DGROUP 00BC, g_disabling_conditions (OTC.bin): 3, 8 afraid, 0Ah asleep, 0Dh
// confused, 1Ch, 1Eh held, 1Fh, 22h, 32h, 39h, then the 0 that ends it. [DR-1.0.1 #313] Shared
// with otc_hit.c's attack_resolve, its second reader, through deck_internal.h (IP-1.0.1.10 §1;
// coding plan CP_313 D-2).
const uint8_t g_disabling_conditions[11] = {0x03, 0x08, 0x0A, 0x0D, 0x1C, 0x1E,
                                            0x1F, 0x22, 0x32, 0x39, 0x00};

// [DR-1.0.1 #309] OTC DGROUP 01C4-0363: the turn's and the loop's messages (OTC.bin). 01E9's
// "INJURED BY POISON GAS." is dead code (CP_309 C-2) and has no copy. The missile's message is
// writable, as the original's DGROUP: combat_message's split would cut it in place (CP_309 C-7,
// D-8; CP_306 R-7).
static const char str_slain_by_gas[] = "%d %s %s SLAIN BY POISON GAS.";              /* 01C4 */
static const char str_are[] = "ARE";                                                 /* 01E2 */
static const char str_is[] = "IS";                                                   /* 01E6 */
static const char str_use_hammer[] = "%s, USE SPIRITUAL HAMMER?";                    /* 0209 */
static const char str_you_are_confused[] = "%s, YOU ARE CONFUSED.";                  /* 0223 */
static const char str_you_are_afraid[] = "%s, YOU ARE AFRAID.";                      /* 0239 */
static const char str_unable_to_attack[] = "%s, YOU ARE UNABLE TO ATTACK.";          /* 024D */
static const char str_guard_attacks[] = "%s, WHO WAS GUARDING, ATTACKS.";            /* 031C */
static char str_too_close_missile[] = "TOO CLOSE TO ATTACK WITH MISSLE WEAPON.";     /* 033B */
static const char str_enters_gas[] = "%s, ENTERS A GAS CLOUD AND IS INCAPACITATED."; /* 0363 */

// ------------------------------------------------------------------------------ helpers

// [DR-1.0.1 #309] TA-1.0.1.10 AD-12 (c) (CP_309 C-5, D-4): c's name when it holds a NUL in its 26
// bytes, else proc_fatal(FATAL_PORT, 0, fn) before the format reads past the field (CP_306 D-7's
// rule). Port-only, untraced.
static const char *turn_name(const CHARACTER *c, const char *fn)
{
    if (memchr(c->name, '\0', sizeof c->name) == NULL) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    return c->name;
}

// [DR-1.0.1 #309] TA-1.0.1.10 AD-12 (c) (CP_309 C-4, D-3): the figure of the order's entry pos.
// The entry below 0 or at or past figures_max, or its figure byte at or past it, is
// proc_fatal(FATAL_PORT, 0, fn): every read of a fight lies below figure_count. Port-only,
// untraced.
static FIGURE *order_figure(int16_t pos, const char *fn)
{
    int16_t max = deck_figures_max(&g_otc);
    if (pos < 0 || pos >= max) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    uint8_t figure = g_otc.init_order[pos].figure;
    if (figure >= max) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    return &g_otc.figures[figure];
}

// [DR-1.0.1 #309] The first code of g_disabling_conditions that c has, else 0: the original's loop,
// which combat_cell_effects holds inline and char_disabling_condition calls. Untraced.
static uint8_t first_disabling(const CHARACTER *c)
{
    for (size_t i = 0; g_disabling_conditions[i] != 0; i++) {
        if (char_has_condition(c, g_disabling_conditions[i]) != 0) {
            return g_disabling_conditions[i];
        }
    }
    return 0;
}

// [DR-1.0.1 #309] The map, the figures (fight) or the walker, the status panel, the cursor and the
// view presented: combat_guards_react's and combat_loop's redraw (CP_309 D-7). Untraced.
static void turn_redraw(bool fight)
{
    mouse_cursor_erase();
    map_draw_tiles(g_otc.map, g_otc.tile_lib, g_otc.view_cell);
    map_draw_dressings(g_otc.map, g_otc.dress_lib, g_otc.view_cell);
    map_draw_danims(g_otc.map, g_otc.tnm_lib, g_otc.view_cell);
    if (fight) {
        figures_draw(g_otc.icon_lib, g_otc.view_cell);
        figure_draw_active_frame();
    } else {
        walker_draw(g_otc.icon_lib, g_otc.view_cell);
    }
    combat_status_draw();
    mouse_cursor_draw();
    drawbuf_mark_dirty(&g_otc.view_rect);
    drawbuf_present();
}

// ------------------------------------------------------------------------------ the order

// [DR-1.0.1 #309] qsort's comparator of the turn order: a's initiative less b's, both bytes
// zero-extended, as a 16-bit value (lowest first; CP_309 D-2). A rule function (TA-1.0.1.10 §4.11).
// Original: OTC init_order_cmp (CODE_04E2:4886)
int16_t init_order_cmp(const void *a, const void *b)
{
    SJ_TRACE_FN();
    const COMBAT_ORDER *pa = a;
    const COMBAT_ORDER *pb = b;
    return (int16_t)((uint16_t)pa->initiative - (uint16_t)pb->initiative);
}

// [DR-1.0.1 #309] With 2 figures or more, the order's figure_count entries sorted by
// init_order_cmp in Borland's order of equal elements (C1's brand_qsort; GD-1.0.1 RL-5). A rule
// function on s (TA-1.0.1.10 §4.11). Original: OTC init_order_sort (CODE_04E2:48BA)
void init_order_sort(OtcState *s)
{
    SJ_TRACE_FN();
    if (s->figure_count > 1) {
        brand_qsort(s->init_order, (uint16_t)s->figure_count, sizeof(COMBAT_ORDER), init_order_cmp);
    }
}

// [DR-1.0.1 #309] A round's turn order: entry i = {figure i, rand(100) from rng, flags 0} for every
// figure, the dead too, then init_order_sort and order_pos 0. A count past figures_max, the order's
// entries, is proc_fatal(FATAL_PORT, 0, "combat_initiative_roll") before the loop (TA-1.0.1.10
// AD-12 (c); CP_309 C-4, D-2). A rule function on s and rng (§4.11). Original: OTC
// combat_initiative_roll (CODE_04E2:48E2)
void combat_initiative_roll(OtcState *s, BorlandRand *rng)
{
    SJ_TRACE_FN();
    if (s->figure_count > deck_figures_max(s)) {
        proc_fatal(FATAL_PORT, 0, "combat_initiative_roll");
    }
    for (int16_t i = 0; i < s->figure_count; i++) {
        COMBAT_ORDER *e = &s->init_order[i];
        e->figure = (uint8_t)i;
        e->initiative = (uint8_t)((int32_t)brand_rand(rng) * 100 / 0x8000);
        e->flags = 0;
    }
    init_order_sort(s);
    s->order_pos = 0;
}

// ------------------------------------------------------------------------------ the turn's start

// [DR-1.0.1 #309] The clouds on the active figure's cell and its disabling condition (CP_309 C-2,
// D-5). A 39h cloud, unless creature_bits 400h: the save (4, 6, 2) against rand(20), below it, 400h
// tested again, condition 39h for 1d4 + 1 rounds, the result 39h. A poison gas (3Ah), unless the
// active one is level 6 or more or undead: each member read; one with hp > 0 slain (hp -10) when
// rand(20) is below 22 (level below 4) or the save + 4, else hp - 1d10, slain below 0, unconscious
// above -10; each slain one's level off its side's sum, alive and able - 1; the record written.
// Every record is freed, the last after its name is formatted (GD-1.0.1 RL-5: the message names
// the last member read; TA-1.0.1.10 §4.6), then "%d %s %s SLAIN BY POISON GAS." (4). The "INJURED"
// branch is dead and not ported. Returns 0 when the figure is dead, else the first disabling
// condition the active one has, else the result. The order's entry through order_figure; a name
// with no NUL is FATAL_PORT "combat_cell_effects" (AD-12 (c)). Original: OTC combat_cell_effects
// (CODE_04E2:4950)
int16_t combat_cell_effects(FIGURE_POS *pos)
{
    SJ_TRACE_FN();
    const char *fn = "combat_cell_effects";
    int16_t result = 0;
    FIGURE *fig = order_figure(g_otc.order_pos, fn);
    if (combat_effect_at(&g_otc, pos->x, pos->y, pos->level, COND_CLOUD) != 0 &&
        (g_otc.active->creature_bits & CREATURE_CLOUD_IMMUNE) == 0) {
        int16_t save = char_save_number(g_otc.active, SAVE_CATEGORY, SAVE_KIND, SAVE_SPELL_LEVEL);
        if ((int16_t)((int32_t)brand_rand(&g_rand) * 20 / 0x8000) < save &&
            (g_otc.active->creature_bits & CREATURE_CLOUD_IMMUNE) == 0) {
            DICE rounds = {.sides = 4, .count = 1, .bonus = 1};
            char_condition_add(g_otc.active, COND_CLOUD, (uint8_t)dice_roll(&g_rand, &rounds));
            result = COND_CLOUD;
        }
    }
    if (combat_effect_at(&g_otc, pos->x, pos->y, pos->level, COND_GAS) != 0) {
        int16_t slain = 0;
        const CHARACTER *a = g_otc.active;
        if (a->level < GAS_LEVEL_IMMUNE && (a->creature_bits & CREATURE_UNDEAD) == 0) {
            CHARACTER *c = NULL;
            for (int16_t i = 0; i < (int16_t)fig->members; i++) {
                if (c != NULL) {
                    mem_free(c, NULL);
                }
                c = figure_member_read(&g_otc, fig, i);
                if (c->hp <= 0) {
                    continue;
                }
                int16_t save = char_save_number(c, SAVE_CATEGORY, SAVE_KIND, SAVE_SPELL_LEVEL);
                int16_t target =
                    c->level < GAS_LEVEL_LOW ? GAS_TARGET_LOW : (int16_t)(save + GAS_TARGET_BONUS);
                bool dead = false;
                if ((int16_t)((int32_t)brand_rand(&g_rand) * 20 / 0x8000) < target) {
                    c->hp = HP_SLAIN;
                    dead = true;
                } else {
                    DICE damage = {.sides = 10, .count = 1, .bonus = 0};
                    c->hp = (int16_t)(c->hp - dice_roll(&g_rand, &damage));
                    dead = c->hp < 0;
                }
                if (dead) {
                    slain = (int16_t)(slain + 1);
                    if (fig->side == 0) {
                        g_otc.crew_levels = (int16_t)(g_otc.crew_levels - c->level);
                    } else {
                        g_otc.enemy_levels = (int16_t)(g_otc.enemy_levels - c->level);
                    }
                    fig->alive = (uint8_t)(fig->alive - 1);
                    fig->able = (uint8_t)(fig->able - 1);
                    if (c->hp > HP_SLAIN) {
                        fig->unconscious = (uint8_t)(fig->unconscious + 1);
                    }
                }
                figure_member_write(&g_otc, c, fig, i);
            }
            if (slain != 0) {
                snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_slain_by_gas, (int)slain,
                         turn_name(c, fn), slain < 2 ? str_is : str_are);
            }
            if (c != NULL) {
                mem_free(c, NULL);
            }
            if (slain != 0) {
                combat_message(g_sprintf_buf, COLOR_GAS);
            }
        }
    }
    if (fig->alive == 0) {
        return 0;
    }
    uint8_t code = first_disabling(g_otc.active);
    if (code != 0) {
        return code;
    }
    return result;
}

// [DR-1.0.1 #309] The first code of g_disabling_conditions (3, 8, 0Ah, 0Dh, 1Ch, 1Eh, 1Fh, 22h,
// 32h, 39h) that c has, in the table's order, else 0. A rule function (TA-1.0.1.10 §4.11).
// Original: OTC char_disabling_condition (CODE_04E2:4CD5)
uint8_t char_disabling_condition(CHARACTER *c)
{
    SJ_TRACE_FN();
    return first_disabling(c);
}

// [DR-1.0.1 #309] The stumble's directions by slot value - 1 (the original's jump table at
// cs:4F30): 1 S, 2 SE, 3 E, 4 NE, 5 N, 6 NW, 7 W, 8 SW.
static const int8_t stumble_dx[STUMBLE_PICKS] = {0, 1, 1, 1, 0, -1, -1, -1};
static const int8_t stumble_dy[STUMBLE_PICKS] = {1, 1, 0, -1, -1, -1, 0, 1};

// [DR-1.0.1 #309] Condition 34h at the turn's start (CP_309 C-2, C-3, D-6): the active figure
// stumbles to a neighbour drawn from a table of the eight directions. GD-1.0.1 PD-32: slot 0 holds
// 8 (south-west), so slots 0-7 hold each direction once and each is tried at most once (slot 8, the
// original's, is never picked). Each pick draws rand(8) until a nonzero slot, at most 48 tries; at
// 48 the first nonzero slot from 0 (below 8) and the last pick. The slot is zeroed; the cell must
// be visible (4) and not opaque and hold no other living figure on the level (the scan skips figure
// order_pos, the deck not compared). No door, stairs or edge test (GD-1.0.1 RL-1). Moves there
// when one is found, with the view; ac_bonus 32h always. The cell through the accessor
// (TA-1.0.1.10 AD-12 (c)). Original: OTC combat_confused_move (CODE_04E2:4D13)
void combat_confused_move(void)
{
    SJ_TRACE_FN();
    uint8_t table[STUMBLE_PICKS + 1] = {8, 1, 2, 3, 4, 5, 6, 7, 8};
    int16_t picks = 0;
    bool found = false;
    int16_t x = 0;
    int16_t y = 0;
    while (!found && picks < STUMBLE_PICKS) {
        int16_t tries = 0;
        int16_t idx = 0;
        do {
            idx = (int16_t)(((int32_t)brand_rand(&g_rand) << 3) / 0x8000);
            tries++;
        } while (table[idx] == 0 && tries < STUMBLE_TRIES);
        if (tries == STUMBLE_TRIES) {
            for (idx = 0; table[idx] == 0 && idx < STUMBLE_PICKS; idx++) {
            }
            picks = STUMBLE_FALLBACK;
        }
        x = (int16_t)(stumble_dx[table[idx] - 1] + g_otc.active_pos->x);
        y = (int16_t)(stumble_dy[table[idx] - 1] + g_otc.active_pos->y);
        table[idx] = 0;
        picks++;
        const OML_CELL *cell = deck_oml_cell(
            g_otc.map, (int32_t)x + (int32_t)y * g_otc.map->h.width, "combat_confused_move");
        if ((cell->flags & CELL_VISIBLE) == 0 || oml_flags_opaque(cell->flags) != 0) {
            continue;
        }
        bool occupied = false;
        for (int16_t i = 0; i < g_otc.figure_count; i++) {
            const FIGURE *f = &g_otc.figures[i];
            if (i != g_otc.order_pos && f->alive != 0 && f->pos.level == g_otc.active_pos->level &&
                f->pos.y == y && f->pos.x == x) {
                occupied = true;
                break;
            }
        }
        found = !occupied;
    }
    if (found) {
        g_otc.active_pos->x = x;
        g_otc.active_pos->y = y;
        combat_view_follow(g_otc.active_pos);
    }
    g_otc.active->ac_bonus = STUMBLE_AC;
}

// ------------------------------------------------------------------------------ the next turn

// [DR-1.0.1 #309] The next figure to act (CP_309 C-2, D-4): the order's entries whose figure has
// able 0 or guards are skipped, the bound tested before each read; past the last, phase 6. Else
// combat_turn_begin; a computer's combatant: phase 1. A player's: combat_cell_effects; a dead
// figure: phase 3. No condition: 34h stumbles; 3Dh asks "%s, USE SPIRITUAL HAMMER?" (B0h): yes
// strikes, phase 3, no clears 3Dh, phase 1, then the panel's redraw; else phase 1. A disabling
// condition: confused (0Dh) or afraid (8) says so (0Fh) and, below rand(100) 50 or 25, the
// computer acts for it (ai_turn, the phase untouched); else "%s, YOU ARE UNABLE TO ATTACK." (0Fh),
// phase 3. The entries through order_figure; a name with no NUL is FATAL_PORT "combat_turn_next"
// (TA-1.0.1.10 AD-12 (c)). Original: OTC combat_turn_next (CODE_04E2:4F40)
void combat_turn_next(void)
{
    SJ_TRACE_FN();
    const char *fn = "combat_turn_next";
    while (g_otc.order_pos < g_otc.figure_count) {
        const FIGURE *f = order_figure(g_otc.order_pos, fn);
        if (f->able != 0 && (f->flags & FIG_GUARDING) == 0) {
            break;
        }
        g_otc.order_pos = (int16_t)(g_otc.order_pos + 1);
    }
    if (g_otc.figure_count <= g_otc.order_pos) {
        g_otc.phase = PHASE_ROUND_END;
        return;
    }
    const FIGURE *fig = order_figure(g_otc.order_pos, fn);
    combat_turn_begin();
    if (g_otc.active->ai != 0) {
        g_otc.phase = PHASE_TURN;
        return;
    }
    int16_t r = combat_cell_effects(g_otc.active_pos);
    if (fig->alive == 0) {
        g_otc.phase = PHASE_DONE;
        return;
    }
    if (r == 0) {
        if (char_has_condition(g_otc.active, COND_STUMBLE) != 0) {
            combat_confused_move();
        }
        if (char_has_condition(g_otc.active, COND_HAMMER) != 0) {
            snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_use_hammer,
                     turn_name(g_otc.active, fn));
            if (gui_confirm_box(g_sprintf_buf, COLOR_BOX) == 0) {
                char_condition_clear(g_otc.active, COND_HAMMER);
                g_otc.phase = PHASE_TURN;
            } else {
                spiritual_hammer_strike();
                g_otc.phase = PHASE_DONE;
            }
            gui_dispatch(g_otc.panel, NULL, NULL, -1);
            return;
        }
        g_otc.phase = PHASE_TURN;
        return;
    }
    uint8_t d = char_disabling_condition(g_otc.active);
    if (d == COND_CONFUSED) {
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_you_are_confused,
                 turn_name(g_otc.active, fn));
        combat_message(g_sprintf_buf, COLOR_MESSAGE);
    }
    if (d == COND_AFRAID) {
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_you_are_afraid,
                 turn_name(g_otc.active, fn));
        combat_message(g_sprintf_buf, COLOR_MESSAGE);
    }
    if (d == COND_CONFUSED &&
        (int16_t)((int32_t)brand_rand(&g_rand) * 100 / 0x8000) < CONFUSED_ACTS) {
        ai_turn();
        return;
    }
    if (d == COND_AFRAID && (int16_t)((int32_t)brand_rand(&g_rand) * 100 / 0x8000) < AFRAID_ACTS) {
        ai_turn();
        return;
    }
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_unable_to_attack,
             turn_name(g_otc.active, fn));
    combat_message(g_sprintf_buf, COLOR_MESSAGE);
    g_otc.phase = PHASE_DONE;
}

// [DR-1.0.1 #309] At each turn's change (CP_309 C-2, D-7): every figure i with able, guarding and
// not yet attacked makes order_pos i, an order position (the figure that turns active is entry i's,
// not figure i: GD-1.0.1 RL-1's wrong guard), and combat_turn_begin; with an enemy adjacent, "%s,
// WHO WAS GUARDING, ATTACKS." (B0h), figure i's flag 8, ai_state 0, phase 1, and the computer's
// turn with the redraw while the phase stays 1. order_pos restored. A name with no NUL is
// FATAL_PORT "combat_guards_react" (TA-1.0.1.10 AD-12 (c)). Original: OTC combat_guards_react
// (CODE_04E2:58E7)
void combat_guards_react(void)
{
    SJ_TRACE_FN();
    int16_t saved = g_otc.order_pos;
    for (int16_t i = 0; i < g_otc.figure_count; i++) {
        FIGURE *f = &g_otc.figures[i];
        if (f->able == 0 || (f->flags & FIG_GUARDING) == 0 ||
            (f->flags & FIG_GUARD_ATTACKED) != 0) {
            continue;
        }
        g_otc.order_pos = i;
        combat_turn_begin();
        if (combat_enemy_adjacent(&g_otc) == 0) {
            continue;
        }
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_guard_attacks,
                 turn_name(g_otc.active, "combat_guards_react"));
        combat_message(g_sprintf_buf, COLOR_BOX);
        f->flags = (uint8_t)(f->flags | FIG_GUARD_ATTACKED);
        g_otc.ai_state = 0;
        g_otc.phase = PHASE_TURN;
        while (g_otc.phase == PHASE_TURN) {
            ai_turn();
            turn_redraw(true);
        }
    }
    g_otc.order_pos = saved;
}

// ------------------------------------------------------------------------------ the loop

// [DR-1.0.1 #309] A step's check and move (figure_step_check_* and figure_move_*), by direction.
typedef struct TurnStep {
    int16_t (*check)(FIGURE_POS *pos);
    void (*move)(FIGURE_POS *pos);
} TurnStep;

enum { DIR_N, DIR_S, DIR_W, DIR_E, DIR_NE, DIR_NW, DIR_SE, DIR_SW, DIRS };

static const TurnStep turn_steps[DIRS] = {
    [DIR_N] = {figure_step_check_n, figure_move_n},
    [DIR_S] = {figure_step_check_s, figure_move_s},
    [DIR_W] = {figure_step_check_w, figure_move_w},
    [DIR_E] = {figure_step_check_e, figure_move_e},
    [DIR_NE] = {figure_step_check_ne, figure_move_ne},
    [DIR_NW] = {figure_step_check_nw, figure_move_nw},
    [DIR_SE] = {figure_step_check_se, figure_move_se},
    [DIR_SW] = {figure_step_check_sw, figure_move_sw},
};

// [DR-1.0.1 #309] A key's direction, the same in a fight and a walk (the original's jump table at
// 1B2E5 and its compares): -48h N, -50h S, -4Bh W, -4Dh E, -49h and 39h NE, -47h and 37h NW, -51h
// and 33h SE, -4Fh and 31h SW; any other code -1 (-4Eh, -4Ch and -4Ah included).
static int step_dir(int16_t code)
{
    switch (code) {
    case -0x48:
        return DIR_N;
    case -0x50:
        return DIR_S;
    case -0x4B:
        return DIR_W;
    case -0x4D:
        return DIR_E;
    case -0x49:
    case 0x39:
        return DIR_NE;
    case -0x47:
    case 0x37:
        return DIR_NW;
    case -0x51:
    case 0x33:
        return DIR_SE;
    case -0x4F:
    case 0x31:
        return DIR_SW;
    default:
        return -1;
    }
}

// [DR-1.0.1 #309] The group of the panel's first button (GUI_BUTTON.group, data + 0Ah), read anew
// at each use as the original's.
static int16_t panel_group(void) { return ((const GUI_BUTTON *)g_otc.panel->data)->group; }

// [DR-1.0.1 #309] After the caller's mouse_hide and button change: the buttons' animations
// started, the mouse shown.
static void buttons_restart(void)
{
    gui_start_anims(g_otc.main_buttons);
    mouse_show();
}

// [DR-1.0.1 #309] A key of the player's turn (CP_309 C-2 step 7): a step whose check passes
// disables delay (1Fh) while it is allowed, clears can_delay and moves (stepped 7). Then, for any
// code, the first move spent enables undo (1Eh). A check of 2 (an enemy there): without a missile
// weapon the attack in the box colours, phase 3 when it ends the turn; with one, "TOO CLOSE TO
// ATTACK WITH MISSLE WEAPON." (0Fh). Otherwise, with a missile weapon, an adjacent enemy disables
// attack (14h) while can_attack is set, and none enables it while it is clear. Returns stepped.
static int16_t fight_key(int16_t code)
{
    int16_t check = 0;
    int16_t stepped = 0;
    int dir = step_dir(code);
    if (dir >= 0) {
        check = turn_steps[dir].check(g_otc.active_pos);
        if (check == 0) {
            if (g_otc.can_delay != 0) {
                gui_button_disable(g_otc.main_buttons, BTN_DELAY);
            }
            g_otc.can_delay = 0;
            turn_steps[dir].move(g_otc.active_pos);
            stepped = STEPPED;
        }
    }
    if ((int16_t)(g_otc.undo_moves - g_otc.moves) == 1) {
        mouse_hide();
        gui_button_enable(g_otc.main_buttons, BTN_UNDO);
        buttons_restart();
    }
    if (check == 2) {
        if (g_otc.weapon_missile == 0) {
            gui_set_colors(GUI_LIGHT, GUI_FACE, GUI_DARK);
            if (combat_attack() != 0) {
                g_otc.phase = PHASE_DONE;
            }
            gui_set_colors(GUI_LIGHT_OTC, GUI_FACE_OTC, GUI_DARK_OTC);
        } else {
            combat_message(str_too_close_missile, COLOR_MESSAGE);
        }
    } else if (g_otc.weapon_missile != 0) {
        int16_t adjacent = combat_enemy_adjacent(&g_otc);
        if (adjacent != 0 && g_otc.can_attack != 0) {
            mouse_hide();
            g_otc.can_attack = 0;
            gui_button_disable(g_otc.main_buttons, BTN_ATTACK);
            buttons_restart();
        } else if (adjacent == 0 && g_otc.can_attack == 0) {
            mouse_hide();
            g_otc.can_attack = 1;
            gui_button_enable(g_otc.main_buttons, BTN_ATTACK);
            buttons_restart();
        }
    }
    return stepped;
}

// [DR-1.0.1 #309] A key of a walk (CP_309 C-2 step 8): a step whose check passes moves and spends
// a move; at 0 moves, phase 33h.
static void walk_key(int16_t code)
{
    int dir = step_dir(code);
    if (dir < 0 || turn_steps[dir].check(g_otc.active_pos) != 0) {
        return;
    }
    turn_steps[dir].move(g_otc.active_pos);
    g_otc.moves = (int16_t)(g_otc.moves - 1);
    if (g_otc.moves == 0) {
        g_otc.phase = PHASE_WALK_ROUND;
    }
}

// [DR-1.0.1 #309] combat_loop's start (CP_309 C-2): the panel and its controls drawn, the panel's
// default, the view presented, over 0. A fight: the first turn and the buttons. A walk: the active
// one's moves, doubled when hasted (1Dh), else halved, at least 1, when slowed (30h).
static void loop_start(void)
{
    deck_combat_panel_draw(g_otc.panel);
    gui_draw_controls(g_otc.panel);
    gui_dispatch(g_otc.panel, NULL, NULL, -1);
    drawbuf_mark_dirty(&g_otc.view_rect);
    drawbuf_present();
    g_otc.over = 0;
    if (g_otc.phase < PHASE_WALK) {
        combat_turn_next();
        combat_buttons_update();
        return;
    }
    g_otc.moves = (int16_t)g_otc.active->move;
    if (char_has_condition(g_otc.active, COND_HASTE) != 0) {
        g_otc.moves = (int16_t)(g_otc.moves * 2);
    } else if (char_has_condition(g_otc.active, COND_SLOW) != 0) {
        g_otc.moves = (int16_t)(g_otc.moves / 2);
        if (g_otc.moves < 1) {
            g_otc.moves = 1;
        }
    }
    g_otc.undo_moves = g_otc.moves;
}

// [DR-1.0.1 #309] [DR-1.0.1 #320] The phases after the input (CP_309 C-2 step 9): a player's step
// into a cloud that disables, "%s, ENTERS A GAS CLOUD AND IS INCAPACITATED." (0Fh) while hp > 0,
// phase 3. Phase 3: the pause's end, g_timer_ticks + combat_delay sar 2 in 16 bits, and its start,
// phase 4. Phase 4 past it: 5; an end that did not wrap also ends once the counter is below the
// pause's start, at its wrap (GD-1.0.1 PD-15, TA-1.0.1.10 AD-22; coding plan CP_320 D-9); an end
// that wraps ends at once (GD-1.0.1 RL-6). Phase 5: the guards,
// order_pos + 1, the next turn or phase 6. Phase 6: round + 1, the round's end; a phase of 31h or
// less then becomes 0 and the pass ends with no redraw (false). Phase 33h: round + 1, the captain's
// moves, the round's end, phase 32h. A name with no NUL is FATAL_PORT "combat_loop" (TA-1.0.1.10
// AD-12 (c)). Returns true for the redraw.
static bool loop_after_input(int16_t stepped)
{
    if (g_otc.phase == PHASE_TURN && g_otc.active->ai == 0 && stepped != 0 &&
        combat_cell_effects(g_otc.active_pos) != 0) {
        if (g_otc.active->hp > 0) {
            snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_enters_gas,
                     turn_name(g_otc.active, "combat_loop"));
            combat_message(g_sprintf_buf, COLOR_MESSAGE);
        }
        g_otc.phase = PHASE_DONE;
    }
    // [DR-1.0.1 #320] GD-1.0.1 PD-15 (AD-22)
    if (g_otc.phase == PHASE_DONE) {
        g_otc.pause_start = g_timer_ticks;
        g_otc.pause_until = (uint16_t)(g_otc.pause_start + (int16_t)(g_prefs.combat_delay >> 2));
        g_otc.phase = PHASE_PAUSE;
    }
    if (g_otc.phase == PHASE_PAUSE &&
        (g_otc.pause_until < g_timer_ticks ||
         (g_otc.pause_until >= g_otc.pause_start && g_timer_ticks < g_otc.pause_start))) {
        g_otc.phase = PHASE_NEXT;
    }
    if (g_otc.phase == PHASE_NEXT) {
        combat_guards_react();
        g_otc.order_pos = (int16_t)(g_otc.order_pos + 1);
        if (g_otc.order_pos < g_otc.figure_count) {
            combat_turn_next();
            combat_buttons_update();
        } else {
            g_otc.phase = PHASE_ROUND_END;
        }
    }
    if (g_otc.phase == PHASE_ROUND_END) {
        g_otc.round = (int16_t)(g_otc.round + 1);
        combat_round_end();
        if (g_otc.phase <= PHASE_FIGHT_LAST) {
            g_otc.phase = PHASE_ROUND;
            return false;
        }
    }
    if (g_otc.phase == PHASE_WALK_ROUND) {
        g_otc.round = (int16_t)(g_otc.round + 1);
        g_otc.moves = (int16_t)g_party.crew[0].move;
        combat_round_end();
        g_otc.phase = PHASE_WALK;
    }
    return true;
}

// [DR-1.0.1 #309] The fight from main until over or quit (CP_309 C-2, D-8): the start, then each
// pass, after game_poll has seen a timer tick: quit or over ends it; phase 0 rolls the order and
// starts the round's first turn; phase 1 with a computer's combatant, its turn; the input through
// the panel (the main panel's buttons, group 100, or the walk's, 67h) or a map click's key; a key
// (type 6, over 0) moves the player's combatant in phase 1 (not under the target panel, 66h) or the
// walker in phase 32h; the phases after it; then the redraw, and quit sets over. Original: OTC
// combat_loop (CODE_04E2:5B8D)
void combat_loop(void)
{
    SJ_TRACE_FN();
    INPUT_EVENT ev;
    GUI_RESULT res;
    memset(&ev, 0, sizeof ev);
    memset(&res, 0, sizeof res);
    loop_start();
    for (;;) {
        if (g_otc.over != 0) {
            return;
        }
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        if (g_otc.quit != 0 || g_otc.over != 0) {
            return;
        }
        if (g_otc.phase == PHASE_ROUND) {
            combat_initiative_roll(&g_otc, &g_rand);
            combat_turn_next();
            combat_buttons_update();
        }
        if (g_otc.phase == PHASE_TURN && g_otc.active->ai != 0) {
            ai_turn();
        }
        int16_t stepped = 0;
        if (input_get(&ev) != 0 || g_gui_state != 0) {
            if (gui_dispatch(g_otc.panel, &res, &ev, g_otc.panel->id) != 0) {
                int16_t group = panel_group();
                if (group == GROUP_MAIN) {
                    combat_main_button(&res);
                } else if (group == GROUP_WALK) {
                    combat_walk_button(&res);
                }
            } else if (ev.type == EV_CLICK) {
                combat_click_to_key(&g_otc, &ev);
            }
            if (ev.type == EV_KEY && g_otc.over == 0) {
                if (g_otc.phase == PHASE_TURN && g_otc.active->ai == 0 &&
                    panel_group() != GROUP_TARGET) {
                    stepped = fight_key(ev.code);
                } else if (g_otc.phase == PHASE_WALK) {
                    walk_key(ev.code);
                }
            }
        }
        if (!loop_after_input(stepped)) {
            continue;
        }
        turn_redraw(g_otc.phase < PHASE_WALK);
        if (g_otc.quit != 0) {
            g_otc.over = 1;
        }
    }
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
