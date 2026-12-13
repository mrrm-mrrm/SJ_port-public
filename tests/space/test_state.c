// [DR-1.0.1 #142] [DR-1.0.1 #146] [DR-1.0.1 #147] [DR-1.0.1 #148] [DR-1.0.1 #150] [DR-1.0.1 #151]
// [DR-1.0.1 #152] [DR-1.0.1 #153] [DR-1.0.1 #155] [DR-1.0.1 #156] [DR-1.0.1 #157] [DR-1.0.1 #159]
// [DR-1.0.1 #160] [DR-1.0.1 #161] [DR-1.0.1 #162] [DR-1.0.1 #163] [DR-1.0.1 #165] [DR-1.0.1 #167]
// [DR-1.0.1 #191] [DR-1.0.1 #192] [DR-1.0.1 #219] [DR-1.0.1 #221] [DR-1.0.1 #223] [DR-1.0.1 #224]
// [DR-1.0.1 #225] [DR-1.0.1 #228] [DR-1.0.1 #229] [DR-1.0.1 #230] [DR-1.0.1 #231] [DR-1.0.1 #232]
// [DR-1.0.1 #233] [DR-1.0.1 #235] [DR-1.0.1 #236] [DR-1.0.1 #237] [DR-1.0.1 #238] [DR-1.0.1 #240]
// [DR-1.0.1 #241] [DR-1.0.1 #243] [DR-1.0.1 #244] [DR-1.0.1 #245] [DR-1.0.1 #265] [DR-1.0.1 #267]
// [DR-1.0.1 #276] [DR-1.0.1 #283] [DR-1.0.1 #345]
// [DR-1.0.1 #270] [DR-1.0.1 #273] [DR-1.0.1 #274] [DR-1.0.1 #275] space.state (TA-1.0.1.6 §4.2,
// §4.8, §4.9, §8; coding plan CP_142 §4): game/space's scene state at its image (space_reset;
// SJ_decomp src/sf3/GLOBALS.tsv and the initializers in src/sf3), the stubs of space_stubs.c under
// space_test_set_unported's hook, and, in the exits build, the stubs and game/shared's game_over
// without it. #146 drops the eight stubs T-2.1 ports (coding plan CP_146 D-8); #147 drops game_new
// (coding plan CP_147 D-7); #148 drops apply_start_mode (coding plan CP_148 D-8); #150 drops
// T-3.1's four (coding plan CP_150 D-9); #151 drops wildspace_tick (coding plan CP_151 D-6); #152
// drops wildspace_view_frame (coding plan CP_152 D-9); #153 drops T-3.4's three (coding plan CP_153
// D-8); #155 drops T-4.1's five (coding plan CP_155 D-8); #156 drops T-4.2's six (coding plan
// CP_156 D-8); #157 drops T-4.3's three (coding plan CP_157 D-7); #159 drops T-5.1's nine (coding
// plan CP_159 D-13); #160 drops T-5.2's five (coding plan CP_160 D-10); #161 drops T-5.3's six
// (coding plan CP_161 §4); #162 drops T-5.4's seven (coding plan CP_162 §4); #163 drops T-5.5's
// ten (coding plan CP_163 §4); [DR-1.0.1 #164] #164 drops shot_impacts_update (coding plan CP_164
// §4); [DR-1.0.1 #165] #165 drops T-5.7's three (coding plan CP_165 §4): 39 remain, view_shake
// first. ST-3 and X-1 call story_stage5_arrive, C6's last stub; X-3 calls captain_has_sceptre, the
// last rule function's stub (T-6.1; [DR-1.0.1 #165] planet_images_free until #165).
// [DR-1.0.1 #167] #167 drops T-6.1's three (coding plan CP_167 §4): 36 remain, load_game_dialog
// first. ST-3 and X-1 call load_game_dialog; X-3 goes, no rule function's stub remaining.
// [DR-1.0.1 #191] #191 drops load_game_dialog and adds C8's combat_panel_setup after crew_menu
// (coding plan CP_191 §4, D-6): 36 remain, disk_menu first; ST-3 and X-1 call combat_panel_setup.
// [DR-1.0.1 #192] #192 drops disk_menu, C7's last (coding plan CP_192 §4, S6): 35 remain,
// encounter_start first; X-2 calls ship_menu.
// [DR-1.0.1 #219] #219 (coding plan CP_219 §4, D-2, D-3, D-5; TA-1.0.1.8 §4.2, §4.9, §8): ST-1
// adds C8's six fields at their image and the new ST-4 their types and PARLEY's; ST-2 calls the
// 100 stubs, C8's 96 under their final prototypes by porting task and C9's four, caplog_date_text
// first and mission_text_show last; X-7 calls the C9 stub trade_screen without the hook.
// [DR-1.0.1 #221] #221 drops T-1.3's five (coding plan CP_221 ST-2): ST-2 calls the 95 that
// remain, enemy_personality_roll first and mission_text_show last.
// [DR-1.0.1 #223] #223 drops T-2.1's six (coding plan CP_223 ST-2): ST-2 calls the 89 that remain,
// enemy_crew_generate first and mission_text_show last.
// [DR-1.0.1 #224] #224 drops T-2.2's seven (coding plan CP_224 ST-2): ST-2 calls the 82 that
// remain, encounter_generate first and mission_text_show last.
// [DR-1.0.1 #225] #225 drops T-2.3's five (coding plan CP_225 ST-2): ST-2 calls the 77 that
// remain, helm_faster first and mission_text_show last; ST-3 and X-1 call cargo_job_manifest, C9's,
// which lasts through C8.
// [DR-1.0.1 #228] #228 drops T-3.1's twelve (coding plan CP_228 ST-2): ST-2 calls the 65 that
// remain, combat_tick first and mission_text_show last.
// [DR-1.0.1 #229] #229 drops T-3.2's seven (coding plan CP_229 ST-2): ST-2 calls the 58 that
// remain, fire_weapons first and mission_text_show last.
// [DR-1.0.1 #230] #230 drops T-3.3's two (coding plan CP_230 ST-2): ST-2 calls the 56 that
// remain, combat_ai_update first and mission_text_show last.
// [DR-1.0.1 #231] #231 drops T-3.4's two (coding plan CP_231 ST-2): ST-2 calls the 54 that
// remain, ship_collision_resolve first and mission_text_show last.
// [DR-1.0.1 #232] #232 drops T-3.5's four (coding plan CP_232 ST-2): ST-2 calls the 50 that
// remain, encounter_award_captain first and mission_text_show last.
// [DR-1.0.1 #233] #233 drops T-3.6's five (coding plan CP_233 ST-2): ST-2 calls the 45 that
// remain, combat_button_press first and mission_text_show last.
// [DR-1.0.1 #235] #235 drops T-4.1's three (coding plan CP_235 ST-2): ST-2 calls the 42 that
// remain, weapons_select_dialog first and mission_text_show last.
// [DR-1.0.1 #236] #236 drops weapons_select_dialog (coding plan CP_236 ST-2): ST-2 calls the 41
// that remain, crew_assign_draw_counts first and mission_text_show last.
// [DR-1.0.1 #237] #237 drops T-4.3's two (coding plan CP_237 ST-2): ST-2 calls the 39 that remain,
// ship_menu first and mission_text_show last.
// [DR-1.0.1 #238] #238 drops T-4.4's six (coding plan CP_238 D-9): ST-2 calls the 33 that remain,
// ship_repair first and mission_text_show last; X-2 calls spell_is_unlearnable (T-6.1's).
// [DR-1.0.1 #239] #239 drops T-4.5's six (coding plan CP_239 D-10): ST-2 calls the 27 that remain,
// cargo_status_screen first and mission_text_show last.
// [DR-1.0.1 #240] #240 drops T-4.7's three (coding plan CP_240 D-6): ST-2 calls the 24 that remain,
// cargo_status_screen first and mission_text_show last.
// [DR-1.0.1 #241] #241 drops T-4.8's four (coding plan CP_241 D-6): ST-2 calls the 20 that remain,
// cargo_status_screen first and mission_text_show last.
// [DR-1.0.1 #243] #243 drops T-5.1's four (coding plan CP_243 D-7): 16 remain. [DR-1.0.1 #244]
// #244 drops T-5.2's four (coding plan CP_244 ST-2): ST-2 calls the 12 that remain,
// cargo_status_screen first and mission_text_show last.
// [DR-1.0.1 #245] #245 drops T-5.3's three (coding plan CP_245 ST-2): ST-2 calls the 9 that remain,
// cargo_status_screen first and mission_text_show last.
// [DR-1.0.1 #247] #247 drops T-6.1's four (coding plan CP_247 ST-2): ST-2 calls the 5 that remain,
// cargo_status_screen first and mission_text_show last; no valued stub remains, so X-2 goes.
// [DR-1.0.1 #248] #248 drops T-4.6's cargo_status_screen (coding plan CP_248 ST-2): ST-2 calls the
// 4 that remain, port_screen first and mission_text_show last.
// [DR-1.0.1 #265] #265 (coding plan CP_265 §4, D-2, D-3, D-6; TA-1.0.1.9 §4.2, §8): ST-1 adds C9's
// port_ledger at its image (zero) and ST-4 its type and STORY_TAGS'; ST-2 calls TA-1.0.1.9 AD-2's
// 63 stubs in place of the four, port_screen first and story_tag_value last, and reads the
// esc_result each of the six with one stores; X-4 calls port_screen with its esc_result.
// [DR-1.0.1 #267] #267 drops T-2.1's eight (coding plan CP_267 §4 "space.state", D-8, D-9): ST-2
// calls the 55 that remain, taxes_pay first and story_tag_value last; ST-5 reads crew_wages_pay's
// stub result through space_test_set_wages_result; X-4 calls taxes_pay.
// [DR-1.0.1 #268] #268 drops T-2.2's three (coding plan CP_268 §4 "space.state", D-5): ST-2 calls
// the 52 that remain, bank_action first and story_tag_value last, and reads the count
// crew_sailors_change's stub stores; ST-5 reads that store in place of the wages' result; X-4 calls
// bank_action.
// [DR-1.0.1 #270] #270 drops T-3.1's five (coding plan CP_270 §4 "space.state"): ST-2 calls the
// 47 that remain, inv_header_read first and story_tag_value last, with one esc stub left,
// tavern_recruit; X-4 calls mission_offer (T-6.3's, so the next five tasks leave it).
// [DR-1.0.1 #272] #272 drops T-4.1's seven (coding plan CP_272 §4 "space.state"): ST-2 calls the
// 40 that remain, shop_buy first and story_tag_value last; t_item goes with the calls.
// [DR-1.0.1 #273] #273 drops T-4.2's three (coding plan CP_273 §4 "space.state"): ST-2 calls the
// 37 that remain, shop_buy_cargo first and story_tag_value last.
// [DR-1.0.1 #274] #274 drops T-4.3's four (coding plan CP_274 §4 "space.state"): ST-2 calls the
// 33 that remain, shop_sell first and story_tag_value last; t_slot goes with the calls.
// [DR-1.0.1 #275] #275 drops T-4.4's three (coding plan CP_275 §4 "space.state"): ST-2 calls the
// 30 that remain, drydock_action first and story_tag_value last; T-4.4's records go with the calls.
// [DR-1.0.1 #276] #276 drops T-4.5's four (coding plan CP_276 §4 "space.state"): ST-2 calls the
// 26 that remain, warehouse_action first and story_tag_value last.
// [DR-1.0.1 #278] #278 drops T-5.1's six (coding plan CP_278 §4 "space.state"): ST-2 calls the
// 20 that remain, trade_screen first and story_tag_value last; ST-3 and X-1 call mission_offer
// (T-6.3's), cargo_job_manifest being ported.
// [DR-1.0.1 #281] #281 drops T-6.1's six (coding plan CP_281 §4 "space.state", D-10): ST-2 calls
// the 10 that remain, story_load_text first and story_tag_value last; the esc and count checks and
// hook_esc go with the test stores, and ST-5 is deleted.
// [DR-1.0.1 #283] #283 drops T-6.3's six, the last stubs (coding plan CP_283 §4 "space.state";
// TA-1.0.1.9 §4.12): ST-2, ST-3, X-1, X-4 and X-7 go with stub_names, t_tags, t_text, t_dst and
// hook_b; ST-1, ST-4, X-5 and X-6 stay. space_unported stays proved by space.start's SA-7 (the
// hook) and X-2 (the fatal).
// [DR-1.0.1 #345] #345 ports game_over (coding plan CP_345 D-5; TA-1.0.1.11 §4.6): X-5 and X-6, the
// exits build's last cases, go with game_over's stub, and the exits build with them; game_over's
// own rows are shared.game_over's.
//
// Plain cases: no files, no time. main refuses to run without SDL's dummy video driver, which
// CTest sets.
//
// [maintenance #389] space_unported and its test hook are gone with the last stub (TA-1.0.1.6 §4.8,
// §4.9; coding plan CP_389 D-2): the include and the NULL registration go. The paragraphs above
// that name the hook or a stub describe the file before #389.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "engine/proc/proc.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"
#include "game/space/space.h"
#include "game/world/world.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "utest.h"

// The analyzer asks for Annex K's snprintf_s and fprintf_s, which are not portable C (TA-1.0.1
// AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// ------------------------------------------------------------------------------- the hooks' logs

// [DR-1.0.1 #345] Hook A, X-6's, goes with X-6 (CP_345 D-5).

// ------------------------------------------------------------------------------ ST-1: the image

// Every byte 5Ah first, so a reset that leaves a field fails; the six initialized values are each
// nonzero, so a reset to zeros alone fails too.
UTEST(state, ST_1_reset_image)
{
    EXPECT_EQ(33, VIEW_SPRITES_MAX);
    EXPECT_EQ((size_t)33, sizeof g_sf3.view_sprites / sizeof g_sf3.view_sprites[0]);
    memset(&g_sf3, 0x5A, sizeof g_sf3);
    ASSERT_EQ(0x5A, g_sf3.status_panel_redraw);
    space_reset();
    const Sf3SceneState *s = &g_sf3;
    // The six initialized fields (GLOBALS.tsv init yes; src/sf3's initializers).
    EXPECT_EQ(-1, s->nav_planet);
    EXPECT_EQ(-1, s->nav_poi);
    EXPECT_EQ(1, s->status_panel_redraw);
    EXPECT_EQ(0x0F, s->nav_marker_color);
    EXPECT_EQ(1, s->dust_outward);
    EXPECT_EQ(1, s->turn_rate);
    // The other scalars and both POINTs.
    EXPECT_EQ(0, s->quit_to_dos);
    EXPECT_EQ(0, s->wild_drawbuf_pos.x);
    EXPECT_EQ(0, s->wild_drawbuf_pos.y);
    EXPECT_EQ(0, s->wild_drawbuf_margin.x);
    EXPECT_EQ(0, s->wild_drawbuf_margin.y);
    EXPECT_EQ(0, s->dust_drift_input);
    EXPECT_EQ(0, s->start_mode);
    EXPECT_TRUE(s->mouse_cursor_image == NULL);
    EXPECT_EQ(0, s->nav_marker_under);
    // Every view sprite, index 32 (past the original's 25, the last) included.
    for (size_t i = 0; i < VIEW_SPRITES_MAX; i++) {
        const VIEW_SPRITE *v = &s->view_sprites[i];
        EXPECT_EQ(0, v->x);
        EXPECT_EQ(0, v->w);
        EXPECT_EQ(0, v->h);
        EXPECT_EQ(0, v->y);
        EXPECT_EQ(0, v->dist);
        EXPECT_EQ(0, v->mode);
        EXPECT_TRUE(v->image == NULL);
    }
    // Every element of each image pointer and array, the last included.
    struct {
        uint8_t *const *p;
        size_t n;
    } const images[] = {
        {s->icon_weapon_ready, 5},    {&s->icon_weapon_loading, 1}, {&s->icon_weapon_broken, 1},
        {s->icon_enemy_ship, 8},      {s->icon_own_ship, 8},        {s->shot_images, 18},
        {s->view_frame_images, 5},    {s->effect_images, 5},        {s->sun_images, 5},
        {s->debris_images, 5},        {s->planet_images, 8},        {s->enemy_ship_images, 9},
        {&s->status_panel_image2, 1}, {&s->status_panel_image, 1},  {&s->save_op_buffer, 1},
    };
    size_t checked = 0;
    for (size_t a = 0; a < sizeof images / sizeof images[0]; a++) {
        for (size_t i = 0; i < images[a].n; i++) {
            EXPECT_TRUE(images[a].p[i] == NULL);
            checked++;
        }
    }
    EXPECT_EQ((size_t)81, checked);
    EXPECT_TRUE(s->panel_saved_chain == NULL);
    EXPECT_TRUE(s->combat_buttons == NULL);
    EXPECT_TRUE(s->nspace_buttons == NULL);
    EXPECT_TRUE(s->wild_drawbuf == NULL);
    // [DR-1.0.1 #219] C8's six (TA-1.0.1.8 §4.2; CP_219 ST-1): enemy_turn_rate 1 (GLOBALS.tsv init
    // yes), the port-only parley_mode -1, the rest zero and NULL. 1 and -1 differ from the fill
    // and from 0, so a missed field, a zero-only reset or an off-by-one fails.
    EXPECT_EQ(0, s->weapon_blink_frame);
    EXPECT_EQ(0, s->ai_weave_side);
    EXPECT_EQ(0, s->ai_weave_time);
    EXPECT_TRUE(s->parley_buttons == NULL);
    EXPECT_EQ(1, s->enemy_turn_rate);
    EXPECT_EQ(-1, s->parley_mode);
    // [DR-1.0.1 #265] C9's port_ledger (TA-1.0.1.9 §4.2; CP_265 ST-1): zero, GLOBALS.tsv no
    // initializer. Every field through the codec: its 42 bytes written over 5Ah are all zero.
    uint8_t ledger[ROL_SIZE];
    memset(ledger, 0x5A, sizeof ledger);
    world_rol_write(&s->port_ledger, ledger);
    for (size_t i = 0; i < sizeof ledger; i++) {
        EXPECT_EQ(0, ledger[i]);
    }
    EXPECT_EQ(0, s->port_ledger.taxes_owed);
    EXPECT_EQ(0, s->port_ledger.sailor_dice.bonus);
}

// ---------------------------------------------------------------------- ST-4: the new types

// [DR-1.0.1 #219] CP_219 ST-4: C8's fields and PARLEY's at GLOBALS.tsv's and core.h's sizes and
// signs (TA-1.0.1.8 §4.2; CP_219 D-1, D-2).
UTEST(state, ST_4_new_types)
{
    Sf3SceneState s;
    memset(&s, 0, sizeof s);
    EXPECT_EQ((size_t)4, sizeof s.weapon_blink_frame);
    EXPECT_EQ((size_t)1, sizeof s.ai_weave_side);
    EXPECT_EQ((size_t)4, sizeof s.ai_weave_time);
    EXPECT_EQ((size_t)1, sizeof s.enemy_turn_rate);
    EXPECT_EQ((size_t)2, sizeof s.parley_mode);
    s.weapon_blink_frame = -1;
    s.ai_weave_time = -1;
    s.parley_mode = -1;
    EXPECT_TRUE(s.weapon_blink_frame < 0);
    EXPECT_TRUE(s.ai_weave_time < 0);
    EXPECT_TRUE(s.parley_mode < 0);
    s.ai_weave_side = 0xFF;
    s.enemy_turn_rate = 0xFF;
    EXPECT_EQ(255, s.ai_weave_side);
    EXPECT_EQ(255, s.enemy_turn_rate);
    static GADGET t_parley_gadget;
    s.parley_buttons = &t_parley_gadget;
    EXPECT_TRUE(s.parley_buttons == &t_parley_gadget);

    PARLEY p;
    memset(&p, 0, sizeof p);
    EXPECT_EQ((size_t)1, sizeof p.mode);
    EXPECT_EQ((size_t)2, sizeof p.choice);
    EXPECT_EQ((size_t)1, sizeof p.gold_pct);
    EXPECT_EQ((size_t)1, sizeof p.cargo_pct);
    p.mode = 0xFF;
    p.choice = -100;
    p.gold_pct = -1;
    p.cargo_pct = -1;
    EXPECT_EQ(255, p.mode);
    EXPECT_EQ(-100, p.choice);
    EXPECT_TRUE(p.gold_pct < 0);
    EXPECT_TRUE(p.cargo_pct < 0);

    // [DR-1.0.1 #265] C9's port_ledger, a ROL, and STORY_TAGS (TA-1.0.1.9 §4.2; CP_265 ST-4).
    EXPECT_EQ(sizeof(ROL), sizeof s.port_ledger);
    ROL rol;
    memset(&rol, 0, sizeof rol);
    rol.taxes_owed = 0x12345;
    s.port_ledger = rol;
    EXPECT_EQ(0x12345, s.port_ledger.taxes_owed);
    STORY_TAGS t;
    memset(&t, 0, sizeof t);
    EXPECT_EQ((size_t)4, sizeof t.reward_bonus);
    EXPECT_EQ((size_t)4, sizeof t.reward);
    t.reward_bonus = -1;
    t.reward = -1;
    EXPECT_TRUE(t.reward_bonus < 0);
    EXPECT_TRUE(t.reward < 0);
    uint8_t *const bytes[11] = {&t.port_mission, &t.delivery,  &t.ship_mission, &t.port_ship_kind,
                                &t.planet_a,     &t.planet_b,  &t.port,         &t.not_planet,
                                &t.ship_type,    &t.ship_kind, &t.prestige};
    EXPECT_EQ((size_t)1, sizeof t.port_mission);
    EXPECT_EQ((size_t)1, sizeof t.prestige);
    for (size_t i = 0; i < 11; i++) {
        *bytes[i] = 0xFF;
        EXPECT_EQ(255, *bytes[i]);
    }
}

// ---------------------------------------------------------------------- [DR-1.0.1 #283] ST-2, ST-3

// [DR-1.0.1 #283] ST-2 (every stub in order under the hook) and ST-3 (a second hook replaces the
// first) go with the last stubs, T-6.3's six (CP_283 §4; TA-1.0.1.9 §4.12).

// ------------------------------------------------------------- [DR-1.0.1 #345] exit paths

// [DR-1.0.1 #345] The exits build goes with its last cases, X-5 and X-6 (game_over's stub, then
// under the hook), when game_over is ported (CP_345 D-5).

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_space_state: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
