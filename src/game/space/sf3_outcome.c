// [DR-1.0.1 #346] game/space: OVL08 whole (TA-1.0.1.11 §4.1, §4.7, AD-1, AD-7, AD-12, AD-13;
// GD-1.0.1 RL-1, RL-4, PD-1, §13 "Designed but never run"; IP-1.0.1.11 T-3.2; coding plan CP_346
// D-1, F-1 to F-10): outcome_cargo_taken, outcome_enemy_surrender_cargo,
// outcome_enemy_surrender_gold and outcome_player_surrender, in the original's steps and order,
// with the strings only they read. Nothing calls the four (AD-7; GD:PD-1): start modes 6-9 never
// reach them. SJ_decomp src/sf3/OVL08.c; SF3's disassembly linear 56950-56B60;
// docs/game/sf3-outcomes.md "Back from the boarding", "Quirks". AD-12: no index comes from data,
// the one format writes at most 27 characters into g_sprintf_buf, and the callees keep their own
// guards (F-7). AD-13: the boxes are C3's own layers and push no save-under record; the two paged
// texts raise no C3:Q-5 case in the shipped fonts (F-6, F-10).
#include "game/space/space.h"
#include "space_internal.h"

#include "engine/gui/gui.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"
#include "game/world/world.h"

#include <stdint.h>
#include <stdio.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// OVL08's strings with their DGROUP offsets (CP_346 F-8). The two file names are OVL08's own
// copies.
SPACE_STRING(str_outcome_gold_cargo_taken, 31, "YOUR GOLD AND CARGO ARE TAKEN.");      /* 1A00 */
SPACE_STRING(str_outcome_op_crg, 7, "op.crg");                                         /* 1A1F */
SPACE_STRING(str_outcome_default_crg, 12, "default.crg");                              /* 1A26 */
SPACE_STRING(str_log_forced_surrender, 31, " ENEMY FORCED US TO SURRENDER.");          /* 1A32 */
SPACE_STRING(str_outcome_receive_gold_cargo_fmt, 30, "YOU RECIEVE %ld GP AND CARGO."); /* 1A51 */
SPACE_STRING(str_log_enemy_surrendered, 20, " ENEMY SURRENDERED.");                    /* 1A6F */
SPACE_STRING(str_outcome_receive_gold_fmt, 20, "YOU RECIEVE %ld GP.");                 /* 1A83 */
SPACE_STRING(str_outcome_enslaved, 32, "YOU AND YOUR CREW ARE ENSLAVED.");             /* 1A97 */
SPACE_STRING(str_outcome_helm_taken_die, 80,
             "YOUR HELM IS TAKEN! YOU AND YOUR CREW ALL DIE IN THE LONELY BLACKNESS OF "
             "SPACE."); /* 1AB7 */
SPACE_STRING(str_outcome_helm_taken_rescued, 151,
             "YOUR HELM IS TAKEN! YOU AND YOUR CREW ALL EXPECT TO DIE IN THE LONELY BLACKNESS OF "
             "SPACE WHEN YOU ARE RESCUED BY THE ELVEN NAVY! THEY GIVE YOU A HELM.");  /* 1B07 */
SPACE_STRING(str_log_rescued_by_navy, 40, " STRANDED BY ENEMY AND RESCUED BY NAVY."); /* 1B9E */

// CP_346 F-1-F-5: the boxes' colour, the officers who pay, the transfer's percent, the d100 and
// its thresholds, the tonnage below which the helm is given, MINOR HELM, game_over's reasons.
enum {
    OC_BOX_COLOR = 0x20,
    OC_OFFICERS = 4,
    OC_PERCENT = 100,
    OC_D100 = 100,
    OC_ENSLAVED = 10,
    OC_CARGO_TAKEN = 60,
    OC_DIE = 50,
    OC_TONNAGE = 60,
    OC_MINOR_HELM = 3,
    OC_REASON_DIE = 1,
    OC_REASON_ENSLAVED = 2
};

// Port-only: the 32-bit add with carry (sf3_loot.c's loot_add32), without a signed overflow.
static int32_t outcome_add32(int32_t a, int32_t b)
{
    uint32_t u = (uint32_t)a + (uint32_t)b;
    return u < 0x80000000u ? (int32_t)u : -(int32_t)~u - 1;
}

// Port-only: a roll of 0 to k - 1 from a draw: r x k / 8000h, C's truncating division as LDIV@'s
// (CP_346 F-2). Written in the function's own body, so that a trace build's rand.tsv names it.
static int16_t outcome_scale(int16_t r, int32_t k) { return (int16_t)((int32_t)r * k / 0x8000); }

#define OUTCOME_ROLL(k) outcome_scale(brand_rand(&g_rand), (k))

// Port-only (CP_346 F-3): the gold of crew[0..3] to enemy_gold (32-bit with carry), each officer's
// made 0; crew[4..9] are never read.
static void outcome_officers_gold(void)
{
    int32_t *enemy_gold = &g_world.enemy_crew.enemy_gold;
    for (int16_t i = 0; i < OC_OFFICERS; i++) {
        *enemy_gold = outcome_add32(*enemy_gold, g_party.crew[i].gold);
        g_party.crew[i].gold = 0;
    }
}

// TA-1.0.1.11 §4.7 (CP_346 F-1, F-3; GD:RL-1): "YOUR GOLD AND CARGO ARE TAKEN." (box, 20h); the
// gold of crew[0..3] to enemy_gold; cargo_transfer(100, op.crg, default.crg); the log " ENEMY
// FORCED US TO SURRENDER.". No draw.
// Original: SF3 outcome_cargo_taken (OVL08:0000)
void outcome_cargo_taken(void)
{
    SJ_TRACE_FN();
    gui_message_box(str_outcome_gold_cargo_taken, OC_BOX_COLOR, 0, 0);
    outcome_officers_gold();
    cargo_transfer(OC_PERCENT, (char *)str_outcome_op_crg, (char *)str_outcome_default_crg);
    caplog_append((char *)str_log_forced_surrender);
}

// TA-1.0.1.11 §4.7 (CP_346 F-1; GD:RL-1): the box of the format itself, "YOU RECIEVE %ld GP AND
// CARGO.", unformatted (kept); enemy_gold to the captain (32-bit with carry), enemy_gold 0;
// cargo_transfer(100, default.crg, op.crg); the log " ENEMY SURRENDERED.". No draw.
// Original: SF3 outcome_enemy_surrender_cargo (OVL08:0066)
void outcome_enemy_surrender_cargo(void)
{
    SJ_TRACE_FN();
    int32_t *enemy_gold = &g_world.enemy_crew.enemy_gold;
    gui_message_box(str_outcome_receive_gold_cargo_fmt, OC_BOX_COLOR, 0, 0);
    g_party.crew[0].gold = outcome_add32(g_party.crew[0].gold, *enemy_gold);
    *enemy_gold = 0;
    cargo_transfer(OC_PERCENT, (char *)str_outcome_default_crg, (char *)str_outcome_op_crg);
    caplog_append((char *)str_log_enemy_surrendered);
}

// TA-1.0.1.11 §4.7 (CP_346 F-1, F-4): "YOU RECIEVE %ld GP." with all 32 bits of enemy_gold in
// g_sprintf_buf and its box (20h); enemy_gold to the captain, enemy_gold 0; the log " ENEMY
// SURRENDERED.". No cargo moves; no draw.
// Original: SF3 outcome_enemy_surrender_gold (OVL08:00AD)
void outcome_enemy_surrender_gold(void)
{
    SJ_TRACE_FN();
    int32_t *enemy_gold = &g_world.enemy_crew.enemy_gold;
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_outcome_receive_gold_fmt, (long)*enemy_gold);
    gui_message_box(g_sprintf_buf, OC_BOX_COLOR, 0, 0);
    g_party.crew[0].gold = outcome_add32(g_party.crew[0].gold, *enemy_gold);
    *enemy_gold = 0;
    caplog_append((char *)str_log_enemy_surrendered);
}

// TA-1.0.1.11 §4.7, AD-12 (CP_346 F-1-F-5, F-7; GD:RL-1, RL-8): a d100 below 10: "YOU AND YOUR CREW
// ARE ENSLAVED." (box) and game_over(2); below 60: outcome_cargo_taken; else a second d100 below
// 50: the die text paged and game_over(1); else the gold of crew[0..3] to enemy_gold,
// cargo_transfer(100, op.crg, default.crg), then the rescue text paged, then a ship below 60 tons
// (signed 16-bit) given helm 3 (MINOR HELM), then the logs " ENEMY FORCED US TO SURRENDER." and "
// STRANDED BY ENEMY AND RESCUED BY NAVY.". Draws: 1 or 2. game_over does not return (proc_exec);
// the return after it is never reached.
// Original: SF3 outcome_player_surrender (OVL08:00FD)
void outcome_player_surrender(void)
{
    SJ_TRACE_FN();
    int16_t d = OUTCOME_ROLL(OC_D100);
    if (d < OC_ENSLAVED) {
        gui_message_box(str_outcome_enslaved, OC_BOX_COLOR, 0, 0);
        game_over(OC_REASON_ENSLAVED);
        return;
    }
    if (d < OC_CARGO_TAKEN) {
        outcome_cargo_taken();
        return;
    }
    if (OUTCOME_ROLL(OC_D100) < OC_DIE) {
        gui_message_paged(str_outcome_helm_taken_die, OC_BOX_COLOR, 0, 0);
        game_over(OC_REASON_DIE);
        return;
    }
    outcome_officers_gold();
    cargo_transfer(OC_PERCENT, (char *)str_outcome_op_crg, (char *)str_outcome_default_crg);
    gui_message_paged(str_outcome_helm_taken_rescued, OC_BOX_COLOR, 0, 0);
    SHIP *ship = &g_world.game.ship;
    if (ship->tonnage < OC_TONNAGE) {
        ship->helm = OC_MINOR_HELM;
    }
    caplog_append((char *)str_log_forced_surrender);
    caplog_append((char *)str_log_rescued_by_navy);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
