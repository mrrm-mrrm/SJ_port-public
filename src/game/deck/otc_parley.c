// [DR-1.0.1 #321] game/deck's OVL20 and OVL12:0000 (TA-1.0.1.10 §4.1, §4.2, §4.10, §4.11, AD-4,
// AD-12, AD-13; GD-1.0.1 RL-1, PD-16, §13; coding plan CP_321 C-1 to C-7, D-1 to D-4): TALK's five
// handlers, parley_demand_surrender, parley_offer_quarter, parley_suggest_withdraw,
// parley_ask_quarter and parley_beg_mercy, in OVL20's offset order, then combat_strength_ratio
// (OVL12:0000), with the six reply tables and the 13 strings they read (SJ_decomp src/otc/OVL20.c,
// src/otc/OVL12.c; docs/game/otc-negotiation.md). An accepted offer ends the fight: over 1 and
// talk_result the start mode SF3 gets (5 both withdraw, 6 they surrender, 7 they pay, 8 we
// surrender, 9 we pay; TA-1.0.1.10 AD-15).
#include "game/deck/deck.h"

#include "engine/gui/gui.h"
#include "engine/proc/proc.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"

#include <stdint.h>

// The original's constants (CP_321 C-3, D-1): the bands, the roll's cap and step, the ratio's
// percent and GD-1.0.1 PD-16's value, the start modes, the box colour, refusal's limits and adds,
// and each later draw's threshold (docs/game/otc-negotiation.md).
enum {
    BAND_WEAK = -20,
    BAND_STRONG = 20,
    ROLL_CAP = 99,
    ROLL_STEP = 5,
    PERCENT = 100,
    RATIO_DIVISOR_ZERO = 21,
    RESULT_WITHDRAW = 5,
    RESULT_THEY_SURRENDER = 6,
    RESULT_THEY_PAY = 7,
    RESULT_WE_SURRENDER = 8,
    RESULT_WE_PAY = 9,
    COLOR_BOX = 0xB0,
    REFUSAL_LIMIT = 0xF0,
    REFUSAL_LIMIT_LARGE = 0xDC,
    REFUSAL_ADD_LAUGH = 10,
    REFUSAL_ADD = 5,
    REFUSAL_ADD_LARGE = 20,
    // DEMAND SURRENDER's strong replies: 1 refused, they surrender below 50; 2 refused, nothing
    // from 70, they surrender from 30, else reply 1; 4 refused, reply 3 below 15.
    DEMAND_SURRENDER_BELOW = 50,
    DEMAND_WITHDRAW_KEEP_FROM = 70,
    DEMAND_WITHDRAW_SURRENDER_FROM = 30,
    DEMAND_ASK_SPARE_BELOW = 15,
    // OFFER QUARTER: the middle reply 2 refused, nothing below 11, the roll again below 30, else
    // "SURRENDER OR DIE."; the strong reply 1 refused, they pay below 65.
    OFFER_RETRY_FROM = 11,
    OFFER_DIE_FROM = 30,
    OFFER_PAY_BELOW = 65,
    // SUGGEST BOTH WITHDRAW: the weak reply 1 refused, accepted from 61; the weak reply 2 refused,
    // accepted below 5, nothing below 25, the fight to the death below 40; the middle reply 1
    // refused, accepted below 80; the middle reply 2 accepted, 9 below 30, else 8; refused,
    // accepted below 40, reply 1 below 75; the strong band laughs below 10.
    SUGGEST_WEAK_ACCEPT_FROM = 61,
    SUGGEST_WEAK_ACCEPT_BELOW = 5,
    SUGGEST_WEAK_RETRY_BELOW = 25,
    SUGGEST_WEAK_FIGHT_BELOW = 40,
    SUGGEST_ACCEPT_BELOW = 80,
    SUGGEST_MERCY_PAY_BELOW = 30,
    SUGGEST_MERCY_ACCEPT_BELOW = 40,
    SUGGEST_MERCY_ASK_BELOW = 75,
    SUGGEST_LAUGH_BELOW = 10,
    // ASK FOR QUARTER, the enemy stronger: we surrender below 10, we pay below 60, else the
    // question; refused, we pay below 25.
    ASK_SURRENDER_BELOW = 10,
    ASK_PAY_BELOW = 60,
    ASK_REFUSED_PAY_BELOW = 25
};

// OTC DGROUP 1C90-1D07: the six reply tables, indexed by the roll / 5 (CP_321 C-2).
static const uint8_t g_parley_demand_odds[20] = {0, 1, 1, 1, 2, 2, 2, 2, 3, 3,
                                                 3, 3, 4, 4, 4, 4, 4, 4, 4, 4}; /* 1C90 */
static const uint8_t g_parley_demand_odds_strong[20] = {0, 0, 1, 1, 1, 1, 1, 1, 2, 2,
                                                        2, 2, 2, 2, 3, 3, 4, 4, 5, 5}; /* 1CA4 */
static const uint8_t g_parley_offer_odds[20] = {0, 1, 1, 1, 2, 2, 2, 2, 3, 3,
                                                3, 3, 4, 4, 4, 4, 4, 4, 4, 4}; /* 1CB8 */
static const uint8_t g_parley_offer_odds_strong[20] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                                                       0, 0, 1, 1, 1, 1, 2, 2, 2, 2}; /* 1CCC */
static const uint8_t g_parley_withdraw_odds_weak[20] = {0, 0, 0, 0, 1, 1, 1, 1, 1, 1,
                                                        2, 2, 2, 2, 2, 3, 3, 3, 3, 3}; /* 1CE0 */
static const uint8_t g_parley_withdraw_odds[20] = {0, 0, 0, 0, 1, 1, 1, 1, 2, 2,
                                                   2, 2, 3, 3, 3, 3, 3, 3, 3, 3}; /* 1CF4 */

// OTC DGROUP 1D08-1ED5: the 13 strings (CP_321 C-2). OTC's CODE_1AD1 naming two of them is a
// switch table the decompiler misread; OVL20 alone reads them.
static const char str_parley_laugh[] =
    "I LAUGH AT YOUR FEEBLE ATTEMPT TO SAVE YOURSELF!"; /* 1D08 */
static const char str_parley_spare_crew_cargo[] =
    "SPARE MY CREW AND CARGO AND I WILL SURRENDER.";                    /* 1D39 */
static const char str_parley_both_withdraw[] = "LET US BOTH WITHDRAW."; /* 1D67 */
static const char str_parley_spare_your_crew[] =
    "SURRENDER, AND I WILL SPARE YOUR CREW.";                                /* 1D7D */
static const char str_parley_demand_surrender[] = "I DEMAND YOUR SURRENDER"; /* 1DA4 */
static const char str_parley_surrender_or_die[] = "SURRENDER OR DIE.";       /* 1DBC */
static const char str_parley_consequences[] = "THEN FACE THE CONSEQUENCES!"; /* 1DCE */
static const char str_parley_withdraw_or_battle[] =
    "WITHDRAW OR FACE MORE BLOODY BATTLE.";                                          /* 1DEA */
static const char str_parley_accept_withdraw[] = "I ACCEPT YOUR OFFER TO WITHDRAW."; /* 1E0F */
static const char str_parley_fight_to_death[] = "WE FIGHT TO THE DEATH!";            /* 1E30 */
static const char str_parley_laugh_crush[] =
    "I LAUGH AT YOUR FEEBLE ATTEMPT TO SAVE YOURSELF! I WILL CRUSH YOU LIKE INSECTS!"; /* 1E47 */
static const char str_parley_may_be_merciful[] = "SURRENDER, AND I MAY BE MERCIFUL.";  /* 1E97 */
static const char str_parley_demand_that_you[] = "I DEMAND THAT YOU SURRENDER!";       /* 1EB9 */

// ------------------------------------------------------------------------------ the helpers

// A product as the original's 16-bit register keeps it (imul; cwd: AX alone).
static int16_t parley_s16(int32_t v)
{
    uint16_t u = (uint16_t)((uint32_t)v & 0xFFFFu);
    return u < 0x8000u ? (int16_t)u : (int16_t)((int32_t)u - 0x10000);
}

// A draw of rand x 100 / 8000h, the original's LXMUL and LDIV: 0-99.
static int16_t parley_rand100(void)
{
    return (int16_t)((int32_t)brand_rand(&g_rand) * PERCENT / 0x8000);
}

// The reply roll (CP_321 C-3): a draw + refusal (zero-extended), capped at 99 (signed), / 5: an
// index 0-19.
static int16_t parley_roll(void)
{
    int16_t roll = (int16_t)(parley_rand100() + g_otc.refusal);
    if (roll > ROLL_CAP) {
        roll = ROLL_CAP;
    }
    return (int16_t)(roll / ROLL_STEP);
}

// An accepted offer: over 1, talk_result the start mode.
static void parley_end(uint8_t result)
{
    g_otc.over = 1;
    g_otc.talk_result = result;
}

// A refusal: refusal + add while it is below limit (8-bit, unsigned).
static void parley_refuse(uint8_t limit, uint8_t add)
{
    if (g_otc.refusal < limit) {
        g_otc.refusal = (uint8_t)(g_otc.refusal + add);
    }
}

// The laugh's box.
static void parley_laugh(void) { gui_message_box(str_parley_laugh, COLOR_BOX, 0, 0); }

// "I ACCEPT YOUR OFFER TO WITHDRAW." and result 5.
static void parley_accept(void)
{
    gui_message_box(str_parley_accept_withdraw, COLOR_BOX, 0, 0);
    parley_end(RESULT_WITHDRAW);
}

// A confirm box's answer: nonzero is yes.
static int parley_yes(const char *text) { return gui_confirm_box(text, COLOR_BOX) != 0; }

// ------------------------------------------------------------------------------ the handlers

// DEMAND SURRENDER (oparly.btn 14h; CP_321 C-3, D-2). A ratio below -20: the laugh, refusal + 10
// (below F0h), no draw. Else the roll; up to 20 g_parley_demand_odds: 0 "SPARE MY CREW AND CARGO
// AND I WILL SURRENDER." (yes 7), 1 "LET US BOTH WITHDRAW." (yes 5, no + 5), 2 "SURRENDER, AND I
// WILL SPARE YOUR CREW." (yes 9, no + 20 below DCh), 3 "I DEMAND YOUR SURRENDER" (yes 8), 4 the
// laugh (+ 5); above 20 g_parley_demand_odds_strong: 0 they surrender (6), 1 as 0, refused 6 for a
// draw below 50, 2 as 1, refused nothing from 70, 6 from 30, else reply 1, 3 as 2, 4 as 3,
// refused reply 3 for a draw below 15, 5 the laugh (+ 5). The middle laugh's doubled F0h test
// (56831, 5683B) is one test, ported once. Original: OTC parley_demand_surrender (OVL20:0000)
void parley_demand_surrender(void)
{
    SJ_TRACE_FN();
    int16_t ratio = combat_strength_ratio(&g_otc);
    if (ratio < BAND_WEAK) {
        parley_laugh();
        parley_refuse(REFUSAL_LIMIT, REFUSAL_ADD_LAUGH);
        return;
    }
    int16_t index = parley_roll();
    if (ratio <= BAND_STRONG) {
        switch (g_parley_demand_odds[index]) {
        case 0:
            if (parley_yes(str_parley_spare_crew_cargo)) {
                parley_end(RESULT_THEY_PAY);
            }
            return;
        case 1:
            if (parley_yes(str_parley_both_withdraw)) {
                parley_end(RESULT_WITHDRAW);
                return;
            }
            parley_refuse(REFUSAL_LIMIT, REFUSAL_ADD);
            return;
        case 2:
            if (parley_yes(str_parley_spare_your_crew)) {
                parley_end(RESULT_WE_PAY);
                return;
            }
            parley_refuse(REFUSAL_LIMIT_LARGE, REFUSAL_ADD_LARGE);
            return;
        case 3:
            if (parley_yes(str_parley_demand_surrender)) {
                parley_end(RESULT_WE_SURRENDER);
            }
            return;
        case 4:
            parley_laugh();
            parley_refuse(REFUSAL_LIMIT, REFUSAL_ADD);
            return;
        default: // the switch's bound (cmp bx,4; ja): no table value reaches it
            return;
        }
    }
    uint8_t reply = g_parley_demand_odds_strong[index];
    for (;;) {
        switch (reply) {
        case 0:
            parley_end(RESULT_THEY_SURRENDER);
            return;
        case 1:
            if (parley_yes(str_parley_spare_crew_cargo)) {
                parley_end(RESULT_THEY_PAY);
                return;
            }
            if (parley_rand100() < DEMAND_SURRENDER_BELOW) {
                parley_end(RESULT_THEY_SURRENDER);
            }
            return;
        case 2: {
            if (parley_yes(str_parley_both_withdraw)) {
                parley_end(RESULT_WITHDRAW);
                return;
            }
            int16_t r = parley_rand100();
            if (r >= DEMAND_WITHDRAW_KEEP_FROM) {
                return;
            }
            if (r >= DEMAND_WITHDRAW_SURRENDER_FROM) {
                parley_end(RESULT_THEY_SURRENDER);
                return;
            }
            reply = 1;
            break;
        }
        case 3:
            if (parley_yes(str_parley_spare_your_crew)) {
                parley_end(RESULT_WE_PAY);
                return;
            }
            parley_refuse(REFUSAL_LIMIT_LARGE, REFUSAL_ADD_LARGE);
            return;
        case 4:
            if (parley_yes(str_parley_demand_surrender)) {
                parley_end(RESULT_WE_SURRENDER);
                return;
            }
            if (parley_rand100() >= DEMAND_ASK_SPARE_BELOW) {
                return;
            }
            reply = 3;
            break;
        case 5:
            parley_laugh();
            parley_refuse(REFUSAL_LIMIT, REFUSAL_ADD);
            return;
        default: // the switch's bound (cmp bx,5; ja): no table value reaches it
            return;
        }
    }
}

// OFFER QUARTER (oparly.btn 15h; CP_321 C-3, D-2). A ratio below -20: as DEMAND SURRENDER. Else
// the roll; up to 20 g_parley_offer_odds: 0 they pay (7), 1 "LET US BOTH WITHDRAW." (yes 5, no
// + 5), 2 "SURRENDER, AND I WILL SPARE YOUR CREW." (yes 9; refused, nothing for a draw below 11,
// the roll again below 30, so one parley can give a second reply (GD-1.0.1 §13, kept), else
// "SURRENDER OR DIE." (yes 8)), 3 "I DEMAND YOUR SURRENDER" (yes 8; no + 20 below DCh and "THEN
// FACE THE CONSEQUENCES!"), 4 the laugh (+ 5); above 20 g_parley_offer_odds_strong: 0 they pay
// (7), 1 "WITHDRAW OR FACE MORE BLOODY BATTLE." (yes 5, refused 7 for a draw below 65), 2 the
// laugh with no refusal (kept). Original: OTC parley_offer_quarter (OVL20:0359)
void parley_offer_quarter(void)
{
    SJ_TRACE_FN();
    int16_t ratio = combat_strength_ratio(&g_otc);
    if (ratio < BAND_WEAK) {
        parley_laugh();
        parley_refuse(REFUSAL_LIMIT, REFUSAL_ADD_LAUGH);
        return;
    }
    for (;;) {
        int16_t index = parley_roll();
        if (ratio > BAND_STRONG) {
            switch (g_parley_offer_odds_strong[index]) {
            case 0:
                parley_end(RESULT_THEY_PAY);
                return;
            case 1:
                if (parley_yes(str_parley_withdraw_or_battle)) {
                    parley_end(RESULT_WITHDRAW);
                    return;
                }
                if (parley_rand100() < OFFER_PAY_BELOW) {
                    parley_end(RESULT_THEY_PAY);
                }
                return;
            case 2:
                parley_laugh();
                return;
            default: // the tests (cmp ax,1; cmp ax,2): no table value reaches it
                return;
            }
        }
        switch (g_parley_offer_odds[index]) {
        case 0:
            parley_end(RESULT_THEY_PAY);
            return;
        case 1:
            if (parley_yes(str_parley_both_withdraw)) {
                parley_end(RESULT_WITHDRAW);
                return;
            }
            parley_refuse(REFUSAL_LIMIT, REFUSAL_ADD);
            return;
        case 2:
            break;
        case 3:
            if (parley_yes(str_parley_demand_surrender)) {
                parley_end(RESULT_WE_SURRENDER);
                return;
            }
            parley_refuse(REFUSAL_LIMIT_LARGE, REFUSAL_ADD_LARGE);
            gui_message_box(str_parley_consequences, COLOR_BOX, 0, 0);
            return;
        case 4:
            parley_laugh();
            parley_refuse(REFUSAL_LIMIT, REFUSAL_ADD);
            return;
        default: // the switch's bound (cmp bx,4; ja): no table value reaches it
            return;
        }
        if (parley_yes(str_parley_spare_your_crew)) {
            parley_end(RESULT_WE_PAY);
            return;
        }
        int16_t r = parley_rand100();
        if (r < OFFER_RETRY_FROM) {
            return;
        }
        if (r >= OFFER_DIE_FROM) {
            if (parley_yes(str_parley_surrender_or_die)) {
                parley_end(RESULT_WE_SURRENDER);
            }
            return;
        }
    }
}

// SUGGEST BOTH WITHDRAW (oparly.btn 16h; CP_321 C-3, D-2): the roll first in every band, and
// never a refusal. Below -20 g_parley_withdraw_odds_weak: 0 accepted (the box, 5), 1 "SURRENDER,
// AND I WILL SPARE YOUR CREW." (yes 9; refused, accepted for a draw from 61), 2 "I DEMAND YOUR
// SURRENDER" (yes 8; refused, accepted below 5, nothing below 25 (the empty retry), "WE FIGHT TO
// THE DEATH!" below 40 with enemy_talks 0 first, so later talk gets "NO RESPONSE."), 3 the paged
// laugh; up to 20 g_parley_withdraw_odds: 0 accepted, 1 as the weak 1 but accepted below 80, 2
// "SURRENDER, AND I MAY BE MERCIFUL." (yes: 9 for a draw below 30, else 8; refused, accepted below
// 40, reply 1 below 75), 3 the laugh; above 20 the laugh for a second draw below 10, else
// accepted. Original: OTC parley_suggest_withdraw (OVL20:05D2)
void parley_suggest_withdraw(void)
{
    SJ_TRACE_FN();
    int16_t ratio = combat_strength_ratio(&g_otc);
    int16_t index = parley_roll();
    if (ratio < BAND_WEAK) {
        switch (g_parley_withdraw_odds_weak[index]) {
        case 0:
            parley_accept();
            return;
        case 1:
            if (parley_yes(str_parley_spare_your_crew)) {
                parley_end(RESULT_WE_PAY);
                return;
            }
            if (parley_rand100() >= SUGGEST_WEAK_ACCEPT_FROM) {
                parley_accept();
            }
            return;
        case 2: {
            if (parley_yes(str_parley_demand_surrender)) {
                parley_end(RESULT_WE_SURRENDER);
                return;
            }
            int16_t r = parley_rand100();
            if (r < SUGGEST_WEAK_ACCEPT_BELOW) {
                parley_accept();
                return;
            }
            // GD-1.0.1 §13, kept: the original jumps back to its switch with r as the reply,
            // which lies above 3, so it returns with nothing.
            if (r < SUGGEST_WEAK_RETRY_BELOW) {
                return;
            }
            if (r < SUGGEST_WEAK_FIGHT_BELOW) {
                g_otc.enemy_talks = 0;
                gui_message_box(str_parley_fight_to_death, COLOR_BOX, 0, 0);
            }
            return;
        }
        case 3:
            gui_message_paged(str_parley_laugh_crush, COLOR_BOX, 0, 0);
            return;
        default: // the switch's bound (cmp bx,3; ja): no table value reaches it
            return;
        }
    }
    if (ratio <= BAND_STRONG) {
        uint8_t reply = g_parley_withdraw_odds[index];
        for (;;) {
            switch (reply) {
            case 0:
                parley_accept();
                return;
            case 1:
                if (parley_yes(str_parley_spare_your_crew)) {
                    parley_end(RESULT_WE_PAY);
                    return;
                }
                if (parley_rand100() < SUGGEST_ACCEPT_BELOW) {
                    parley_accept();
                }
                return;
            case 2: {
                if (parley_yes(str_parley_may_be_merciful)) {
                    parley_end(parley_rand100() < SUGGEST_MERCY_PAY_BELOW ? RESULT_WE_PAY
                                                                          : RESULT_WE_SURRENDER);
                    return;
                }
                int16_t r = parley_rand100();
                if (r < SUGGEST_MERCY_ACCEPT_BELOW) {
                    parley_accept();
                    return;
                }
                if (r >= SUGGEST_MERCY_ASK_BELOW) {
                    return;
                }
                reply = 1;
                break;
            }
            case 3:
                parley_laugh();
                return;
            default: // the switch's bound (cmp bx,3; ja): no table value reaches it
                return;
            }
        }
    }
    if (parley_rand100() < SUGGEST_LAUGH_BELOW) {
        parley_laugh();
        return;
    }
    parley_accept();
}

// ASK FOR QUARTER (oparly.btn 17h; CP_321 C-3, D-2): a ratio of 0 or more gives 9 without a word
// or a draw (GD-1.0.1 §13, kept); below 0 a draw: below 10 we surrender (8), below 60 we pay (9),
// else "I DEMAND THAT YOU SURRENDER!" (yes 8; refused, 9 for a draw below 25). Never a refusal.
// Original: OTC parley_ask_quarter (OVL20:0951)
void parley_ask_quarter(void)
{
    SJ_TRACE_FN();
    if (combat_strength_ratio(&g_otc) >= 0) {
        parley_end(RESULT_WE_PAY);
        return;
    }
    int16_t d = parley_rand100();
    if (d < ASK_SURRENDER_BELOW) {
        parley_end(RESULT_WE_SURRENDER);
        return;
    }
    if (d < ASK_PAY_BELOW) {
        parley_end(RESULT_WE_PAY);
        return;
    }
    if (parley_yes(str_parley_demand_that_you)) {
        parley_end(RESULT_WE_SURRENDER);
        return;
    }
    if (parley_rand100() < ASK_REFUSED_PAY_BELOW) {
        parley_end(RESULT_WE_PAY);
    }
}

// BEG FOR MERCY (oparly.btn 18h): we surrender (8), no ratio, draw or box. Original: OTC
// parley_beg_mercy (OVL20:0A10)
void parley_beg_mercy(void)
{
    SJ_TRACE_FN();
    parley_end(RESULT_WE_SURRENDER);
}

// ------------------------------------------------------------------------------ the ratio

// The level sums' ratio (CP_321 C-3, C-4, D-3): with the enemy's sum greater, -(the 16-bit
// enemy x 100 / ours / 100), else the 16-bit ours x 100 / the enemy's / 100, each division
// truncating toward 0 as idiv. Kept (GD-1.0.1 §13): the 16-bit product, so a sum above 327 can
// give a wrong value of either sign. GD-1.0.1 PD-16: a divisor of 0 gives 21 for the enemy's sum,
// -21 for ours. TA-1.0.1.10 AD-12: the first division's overflow (a product of -32768 by -1,
// which no shipped fight forms: CP_321 C-4) is proc_fatal(FATAL_PORT, 0, "combat_strength_ratio")
// before it. Reads crew_levels and enemy_levels only, draws nothing (TA-1.0.1.10 §4.11). Original:
// OTC combat_strength_ratio (OVL12:0000)
int16_t combat_strength_ratio(const OtcState *s)
{
    SJ_TRACE_FN();
    int16_t dividend = s->crew_levels;
    int16_t divisor = s->enemy_levels;
    int16_t sign = 1;
    if (s->enemy_levels > s->crew_levels) {
        dividend = s->enemy_levels;
        divisor = s->crew_levels;
        sign = -1;
    }
    // GD-1.0.1 PD-16
    if (divisor == 0) {
        return (int16_t)(RATIO_DIVISOR_ZERO * sign);
    }
    int16_t product = parley_s16((int32_t)dividend * PERCENT);
    if (product == INT16_MIN && divisor == -1) {
        proc_fatal(FATAL_PORT, 0, "combat_strength_ratio");
    }
    int16_t quotient = (int16_t)(product / divisor);
    return (int16_t)(quotient / PERCENT * sign);
}
