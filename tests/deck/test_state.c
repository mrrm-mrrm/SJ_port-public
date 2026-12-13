// [DR-1.0.1 #300] [DR-1.0.1 #313] [DR-1.0.1 #314] [DR-1.0.1 #316] [DR-1.0.1 #320] [DR-1.0.1 #321]
// [maintenance #389] deck.state
// (TA-1.0.1.10 §4.2, §4.12, §8; coding plan CP_300 §4, D-10): game/deck's scene state at its image
// (deck_reset; SJ_decomp src/otc/GLOBALS.tsv), the types, the stubs of deck_stubs.c under
// deck_test_set_unported's hook, and, in the exits build, the stubs without it. ST-2 calls deck.h's
// 189 functions in its order, otc_main first and combat_strength_ratio last; each porting task
// drops its group (IP-1.0.1.10 §1). [DR-1.0.1 #302] T-2.1 drops its 15 and X-4 with otc_main's
// stub: ST-2 calls the 174 left, combat_cleanup first (coding plan CP_302 D-10). [DR-1.0.1 #303]
// T-2.2 drops its 3: ST-2 calls the 171 left, map_draw_target_mark first (coding plan CP_303 D-7).
// [DR-1.0.1 #305] T-3.1 drops its 18: ST-2 calls the 153 left, combat_death_sound first (coding
// plan CP_305 §4). [DR-1.0.1 #306] T-3.2 drops its 11: ST-2 calls the 142 left,
// combat_enemy_adjacent first (coding plan CP_306 §4). [DR-1.0.1 #308] T-4.1 drops its 23: ST-2
// calls the 119 left, init_order_cmp first (coding plan CP_308 §4). [DR-1.0.1 #309] T-4.2 drops its
// 9: ST-2 calls the 110 left, combat_negotiate first; ST-3 calls combat_round_end in combat_loop's
// place (coding plan CP_309 §4). [DR-1.0.1 #310] T-4.3 drops its 11: ST-2 calls the 99 left,
// target_click_to_cell first; ST-3 calls target_click_to_cell in combat_round_end's place (coding
// plan CP_310 §4). [DR-1.0.1 #312] T-5.1 drops its 25: ST-2 calls the 74 left, combat_item_read
// first; ST-3 calls combat_item_read in target_click_to_cell's place (coding plan CP_312 §4).
// [DR-1.0.1 #313] T-5.2 drops its 16: ST-2 calls the 58 left, combat_attack_member first; ST-3
// calls combat_attack_member in combat_item_read's place (coding plan CP_313 §4). [DR-1.0.1 #314]
// T-5.3 drops its 10: ST-2 calls the 48 left, figure_spell_damage first, with combat_item_choose's
// test choice unset (its 0); ST-3 calls figure_spell_damage in combat_attack_member's place (coding
// plan CP_314 §4). [DR-1.0.1 #316] T-6.1 drops its 16: ST-2 calls the 32 left, spell_effect_apply
// first; ST-3 calls spell_effect_apply in figure_spell_damage's place (coding plan CP_316 §4).
// [DR-1.0.1 #317] T-6.2 drops its 7: ST-2 calls the 25 left, ai_path_step first; ST-3 calls
// ai_path_step in spell_effect_apply's place (coding plan CP_317 §4). [DR-1.0.1 #319] T-7.1 drops
// its 11: ST-2 calls the 14 left, ai_action_run first; ST-3 calls ai_action_run in ai_path_step's
// place (coding plan CP_319 §4). [DR-1.0.1 #320] T-7.2 drops its 8: ST-2 calls the 6 left,
// parley_demand_surrender first; ST-3 calls parley_demand_surrender in ai_action_run's place; ST-1
// adds GD-1.0.1 PD-15's two start fields (coding plan CP_320 §4, D-9). [DR-1.0.1 #321] T-7.3 drops
// the last 6: no stub is left, so ST-2, ST-3 and the exits call deck_unported itself, and X-2, a
// valued stub's, goes (coding plan CP_321 D-6).
//
// [maintenance #389] Plain cases: no files, no time. deck_unported, its hook and deck_stubs.c are
// gone with the last stub (TA-1.0.1.10 §4.12; coding plan CP_389 D-2 (f)), and with them ST-2,
// ST-3, the exits build and its X-1 and X-3: ST-1 and ST-4 remain. The paragraph above that names
// the stubs, the hook or the exits describes the file before #389. A fatal shows a box, so main
// refuses to run without SDL's dummy video driver, which keeps it on stderr.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "game/deck/deck.h"
#include "game/world/world.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "utest.h"

// The analyzer asks for Annex K's fprintf_s, which is not portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// ------------------------------------------------------------------------------ ST-1: the image

// True when every one of n bytes is zero.
static bool all_zero(const uint8_t *p, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        if (p[i] != 0) {
            return false;
        }
    }
    return true;
}

// A record written through its codec into a buffer of 5Ah: all its bytes zero.
static bool danim_zero(const OML_DANIM *d)
{
    uint8_t b[OML_DANIM_SIZE];
    memset(b, 0x5A, sizeof b);
    world_oml_danim_write(d, b);
    return all_zero(b, sizeof b);
}

static bool item_zero(const ITEM *it)
{
    uint8_t b[ITEM_SIZE];
    memset(b, 0x5A, sizeof b);
    world_item_write(it, b);
    return all_zero(b, sizeof b);
}

static bool character_zero(const CHARACTER *c)
{
    static uint8_t b[CHARACTER_SIZE];
    memset(b, 0x5A, sizeof b);
    world_character_write(c, b);
    return all_zero(b, sizeof b);
}

static bool pos_zero(const FIGURE_POS *p)
{
    return p->facing == 0 && p->deck == 0 && p->level == 0 && p->x == 0 && p->y == 0 &&
           p->width == 0 && p->height == 0 && p->icon == 0;
}

// Every byte 5Ah first, so a reset that leaves a field fails; msg_lines' 4 is nonzero and neither
// 3 nor 5, so a reset to zeros alone, or to another value, fails too.
UTEST(state, ST_1_reset_image)
{
    memset(&g_otc, 0x5A, sizeof g_otc);
    ASSERT_EQ(0x5A, g_otc.loot);
    deck_reset();
    const OtcState *s = &g_otc;
    // The one initialized field (GLOBALS.tsv 00C9 init 4).
    EXPECT_EQ(4, s->msg_lines);
    // The cluster's scalars.
    const int cluster_bytes[] = {s->loot,     s->enemy_talks,    s->negotiated, s->talk_result,
                                 s->refusal,  s->weapon_missile, s->can_attack, s->phase,
                                 s->ai_state, s->target_mode,    s->can_delay,  s->song};
    for (size_t i = 0; i < sizeof cluster_bytes / sizeof cluster_bytes[0]; i++) {
        EXPECT_EQ(0, cluster_bytes[i]);
    }
    const int cluster_words[] = {
        s->enemy_levels,  s->crew_levels,  s->target_x,    s->target_y,
        s->deck,          s->level,        s->order_pos,   s->undo_x,
        s->undo_y,        s->moves,        s->undo_moves,  s->undo_level,
        s->undo_deck,     s->view_cell,    s->view_row,    s->view_col,
        s->margin,        s->over,         s->enemy_count, s->crew_count,
        s->officer_count, s->figure_count, s->ship_type,   s->enemy_ship_type,
        s->effect_count,  s->effect_max,   s->round,       s->pause_until,
        s->ticks};
    EXPECT_EQ((size_t)29, sizeof cluster_words / sizeof cluster_words[0]);
    for (size_t i = 0; i < sizeof cluster_words / sizeof cluster_words[0]; i++) {
        EXPECT_EQ(0, cluster_words[i]);
    }
    // The cluster's pointers.
    EXPECT_TRUE(s->crew_items == NULL);
    EXPECT_TRUE(s->enemy_items == NULL);
    EXPECT_TRUE(s->map == NULL);
    EXPECT_TRUE(s->panel == NULL);
    EXPECT_TRUE(s->dress_lib == NULL);
    EXPECT_TRUE(s->tnm_lib == NULL);
    EXPECT_TRUE(s->icon_lib == NULL);
    EXPECT_TRUE(s->spellanm10 == NULL);
    EXPECT_TRUE(s->spellanm11 == NULL);
    EXPECT_TRUE(s->spellanm_file == NULL);
    EXPECT_TRUE(s->tile_lib == NULL);
    EXPECT_TRUE(s->active_pos == NULL);
    EXPECT_TRUE(s->active == NULL);
    EXPECT_TRUE(pos_zero(&s->walker));
    EXPECT_TRUE(s->map_file == NULL);
    EXPECT_TRUE(s->enemy_map_file == NULL);
    EXPECT_TRUE(s->items_file == NULL);
    EXPECT_TRUE(s->board_file == NULL);
    EXPECT_TRUE(s->opcrew_file == NULL);
    EXPECT_TRUE(s->figures == NULL);
    EXPECT_TRUE(s->init_order == NULL);
    // The three animations, the item and the port-only base through their codecs.
    EXPECT_TRUE(danim_zero(&s->spell_anim));
    EXPECT_TRUE(danim_zero(&s->anim10));
    EXPECT_TRUE(danim_zero(&s->anim11));
    EXPECT_TRUE(s->effects == NULL);
    EXPECT_TRUE(s->bwood == NULL);
    // Every array element, the last included.
    EXPECT_TRUE(all_zero((const uint8_t *)s->weapon_name, sizeof s->weapon_name));
    EXPECT_EQ(0, s->weapon_name[30]);
    EXPECT_TRUE(all_zero(s->icon_slots, sizeof s->icon_slots));
    EXPECT_EQ(0, s->icon_slots[47]);
    // The other globals.
    EXPECT_EQ(0, s->ai_door_side);
    EXPECT_EQ(0, s->msg_line);
    EXPECT_EQ(0, s->oml_cells_max);
    EXPECT_EQ(0, s->oml_dressings_max);
    EXPECT_EQ(0, s->oml_danims_max);
    EXPECT_EQ(0, s->icon_id_count);
    EXPECT_EQ(0, s->drawbuf_pos.x);
    EXPECT_EQ(0, s->drawbuf_pos.y);
    EXPECT_EQ(0, s->drawbuf_margin.x);
    EXPECT_EQ(0, s->drawbuf_margin.y);
    EXPECT_TRUE(s->mouse_cursor_image == NULL);
    EXPECT_EQ(0, s->quit);
    EXPECT_TRUE(s->drawbuf == NULL);
    EXPECT_EQ(0, s->msg_until);
    for (size_t i = 0; i < 50; i++) {
        EXPECT_EQ(0, s->danim_ticks[i]);
    }
    EXPECT_EQ(0, s->danim_ticks[49]);
    EXPECT_EQ(0, s->anim_ticks[0]);
    EXPECT_EQ(0, s->anim_ticks[1]);
    EXPECT_EQ(0, s->spell_anim_tick);
    EXPECT_EQ(0, s->vis_y_max);
    EXPECT_EQ(0, s->vis_y_min);
    EXPECT_EQ(0, s->vis_x_max);
    EXPECT_EQ(0, s->vis_x_min);
    EXPECT_EQ(0, s->view_rect.x1);
    EXPECT_EQ(0, s->view_rect.y1);
    EXPECT_EQ(0, s->view_rect.x2);
    EXPECT_EQ(0, s->view_rect.y2);
    EXPECT_EQ(0, s->ai_start_x);
    EXPECT_EQ(0, s->ai_start_y);
    EXPECT_EQ(0, s->adjacent_x);
    EXPECT_EQ(0, s->adjacent_y);
    EXPECT_EQ(0, s->ai_tactic);
    EXPECT_EQ(0, s->ai_action);
    EXPECT_EQ(0, s->ai_turn_reset_byte);
    EXPECT_EQ(0, s->ai_path_step);
    EXPECT_EQ(0, s->ai_path_len);
    EXPECT_EQ(0, s->ai_next_state);
    EXPECT_EQ(0, s->ai_pause_until);
    EXPECT_TRUE(item_zero(&s->ai_item));
    EXPECT_TRUE(s->ai_item_slot == NULL);
    EXPECT_TRUE(all_zero(s->ai_path, sizeof s->ai_path));
    EXPECT_EQ(0, s->ai_path[23]);
    EXPECT_TRUE(s->mask_shape == NULL);
    EXPECT_TRUE(s->target_buttons == NULL);
    EXPECT_TRUE(s->walk_buttons == NULL);
    EXPECT_TRUE(s->parley_buttons == NULL);
    EXPECT_TRUE(s->main_buttons == NULL);
    // The port-only fields. [DR-1.0.1 #320] PD-15's starts (TA-1.0.1.10 AD-22).
    EXPECT_TRUE(s->sailor_index == NULL);
    EXPECT_TRUE(character_zero(&s->active_base));
    EXPECT_TRUE(s->ai_item_source == NULL);
    EXPECT_EQ(0, s->pause_start);
    EXPECT_EQ(0, s->ai_pause_start);
}

// ------------------------------------------------------------------------------ ST-4: the types

// The widths and signs TA-1.0.1 AD-7 gives the original's types.
UTEST(state, ST_4_types)
{
    OtcState s;
    memset(&s, 0, sizeof s);
    EXPECT_EQ((size_t)1, sizeof s.loot);
    EXPECT_EQ((size_t)1, sizeof s.talk_result);
    s.loot = (uint8_t)0xFF;
    s.talk_result = (uint8_t)0xFF;
    EXPECT_EQ(255, s.loot);
    EXPECT_EQ(255, s.talk_result);
    EXPECT_EQ((size_t)2, sizeof s.round);
    s.round = (int16_t)-1;
    EXPECT_EQ(-1, s.round);
    EXPECT_EQ((size_t)2, sizeof s.ticks);
    s.ticks = (uint16_t)0xFFFF;
    EXPECT_EQ(65535, s.ticks);
    EXPECT_EQ((size_t)4, sizeof s.msg_until);
    s.msg_until = -1;
    EXPECT_EQ(-1, s.msg_until);
    COMBAT_ITEM ci;
    COMBAT_EFFECT ce;
    FIGURE_POS pos;
    EXPECT_EQ((size_t)1, sizeof ci.quantity);
    EXPECT_EQ((size_t)1, sizeof ce.level);
    ci.quantity = (int8_t)-1;
    ce.level = (int8_t)-1;
    EXPECT_EQ(-1, ci.quantity);
    EXPECT_EQ(-1, ce.level);
    EXPECT_EQ((size_t)2, sizeof pos.deck);
    pos.deck = (int16_t)-1;
    EXPECT_EQ(-1, pos.deck);
    AiActionChooseDecision d;
    d.cast = true;
    EXPECT_TRUE(d.cast);
    // _Generic tells bool from a 1-byte uint8_t, which sizeof cannot.
    EXPECT_EQ(1, _Generic(d.cast, bool: 1, default: 0));
}

UTEST_STATE();

// [maintenance #389] A fatal from a broken image would show a box that waits for OK: the cases
// need SDL's dummy video driver, which CTest sets (as space.state's after #345).
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_deck_state: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
