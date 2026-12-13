// [DR-1.0.1 #270] game/space: the bank, the temple and the hall (TA-1.0.1.9 §2, §4.1, §4.2, §4.4,
// §4.11, §12 seam 3, AD-1, AD-4, AD-5, AD-10, AD-12; GD-1.0.1 RL-1, RL-4, RL-5, PD-48, §13;
// IP-1.0.1.9 T-3.1; coding plan CP_270 D-1 to D-7): bank_action, temple_action, the rule function
// governor_invitation, governor_audience and hall_action, with the three cure tables and the
// strings only they read (TA-1.0.1.9 §4.2). SJ_decomp src/sf3/OVL27.c and SF3's disassembly (linear
// 6A6A0-6B88B; the jump tables at OVL27:0CDE and OVL27:11EC); docs/game/sf3-ports.md "The bank",
// "The temple", "The government hall", "Quirks"; docs/game/sf3-missions.md "The used-mission
// marks".
#include "game/space/space.h"
#include "space_internal.h"

#include "engine/anim/anim.h"
#include "engine/gui/gui.h"
#include "engine/proc/proc.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"
#include "game/world/world.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// The strings, each under its original name with its DGROUP offset (CP_270 D-1): this file is
// their only reader. "%ld" (346E) is this file's own; sf3_port.c has OVL06's (15CC).
SPACE_STRING(str_bank_owe_loan_fmt, 26, "YOU OWE %ld ON YOUR LOAN.");                    /* 3454 */
SPACE_STRING(str_bank_ld_fmt, 4, "%ld");                                                 /* 346E */
SPACE_STRING(str_bank_borrow_prompt, 32, "HOW MUCH DO YOU WANT TO BORROW.");             /* 3472 */
SPACE_STRING(str_bank_cant_loan, 36, "SORRY, WE CAN'T LOAN YOU THAT MUCH.");             /* 3492 */
SPACE_STRING(str_bank_loan_fmt, 31, "YOU NOW HAVE A LOAN OF %ld GP.");                   /* 34B6 */
SPACE_STRING(str_bank_no_collateral, 38, "SORRY, YOU HAVEN'T ENOUGH COLLATERAL.");       /* 34D5 */
SPACE_STRING(str_bank_make_payment_fmt, 38, "YOU HAVE A LOAN OF %ld, MAKE PAYMENT?");    /* 34FB */
SPACE_STRING(str_bank_payment_title, 19, "MAKE LOAN PAYMENT.");                          /* 3521 */
SPACE_STRING(str_bank_not_enough_gold, 32, "YOU DO NOT HAVE THAT MUCH GOLD.");           /* 3534 */
SPACE_STRING(str_bank_now_owe_fmt, 21, "YOUR NOW OWE %ld GP.");                          /* 3554 */
SPACE_STRING(str_bank_deposit_title, 14, "MAKE DEPOSIT.");                               /* 3569 */
SPACE_STRING(str_bank_deposit_fmt, 22, "YOU DEPOSIT %ld GOLD.");                         /* 3577 */
SPACE_STRING(str_bank_no_money, 30, "YOU HAVE NO MONEY TO DEPOSIT.");                    /* 358D */
SPACE_STRING(str_bank_withdraw_title, 15, "MAKE WITHDRAWL");                             /* 35AB */
SPACE_STRING(str_bank_not_enough_in_bank, 39, "YOU DO NOT HAVE THAT MUCH IN THE BANK."); /* 35BA */
SPACE_STRING(str_bank_withdraw_fmt, 23, "YOU WITHDRAW %ld GOLD.");                       /* 35E1 */
SPACE_STRING(str_bank_empty, 31, "YOU HAVE NO MONEY IN THE BANK.");                      /* 35F8 */
SPACE_STRING(str_cond_diseased, 9, "DISEASED");                                          /* 3617 */
SPACE_STRING(str_cond_poisoned, 9, "POISONED");                                          /* 3620 */
SPACE_STRING(str_cond_paralysed, 10, "PARALYSED");                                       /* 3629 */
SPACE_STRING(str_cond_petrified, 10, "PETRAFIED");                                       /* 3633 */
SPACE_STRING(str_temple_bless_prompt, 33, "BLESS YOU SHIP AND CREW? (100GP)");           /* 363D */
SPACE_STRING(str_temple_bless_poor_fmt, 34, "%s, YOU CANNOT AFFORD A BLESSING.");        /* 365E */
SPACE_STRING(str_temple_blessed_fmt, 36, "%s, YOUR SHIP AND CREW ARE BLESSED.");         /* 3680 */
SPACE_STRING(str_temple_select_heal, 22, "SELECT PLAYER TO HEAL");                       /* 36A4 */
SPACE_STRING(str_temple_not_injured_fmt, 25, "%s, YOU ARE NOT INJURED.");                /* 36BA */
SPACE_STRING(str_temple_dead_fmt, 18, "%s, YOU ARE DEAD!");                              /* 36D3 */
SPACE_STRING(str_temple_heal_poor_fmt, 36, "%s, YOU CANNOT AFFORD OUR SERVICES.");       /* 36E5 */
SPACE_STRING(str_temple_heal_points_fmt, 45,
             "ENTER POINTS TO HEAL. (NEED %ld  AFFORD %ld)");                           /* 3709 */
SPACE_STRING(str_temple_select_cure, 22, "SELECT PLAYER TO CURE");                      /* 3736 */
SPACE_STRING(str_temple_cure_poor_fmt, 31, "%s, CANNOT AFFORD TO BE CURED.");           /* 374C */
SPACE_STRING(str_temple_cure_pay_fmt, 22, "%s, PAY %ld FOR CURE?");                     /* 376B */
SPACE_STRING(str_temple_is_not_fmt, 14, "%s IS NOT %s.");                               /* 3781 */
SPACE_STRING(str_temple_select_restore, 25, "SELECT PLAYER TO RESTORE");                /* 378F */
SPACE_STRING(str_temple_not_drained_fmt, 31, "%s, YOU HAVE NOT BEEN DRAINED.");         /* 37A8 */
SPACE_STRING(str_temple_restore_poor_fmt, 38, "%s, YOU CANNOT AFFORD TO BE RESTORED."); /* 37C7 */
SPACE_STRING(str_temple_restore_pay_fmt, 33, "%s, PAY %ld GOLD TO BE RESTORED?");       /* 37ED */
SPACE_STRING(str_temple_select_raise, 23, "SELECT PLAYER TO RAISE");                    /* 380E */
SPACE_STRING(str_temple_not_dead_fmt, 22, "%s, YOU ARE NOT DEAD.");                     /* 3825 */
SPACE_STRING(str_temple_raise_poor_fmt, 36, "%s, YOU CANNOT AFFORD TO BE RAISED.");     /* 383B */
SPACE_STRING(str_temple_raise_pay_fmt, 31, "%s, PAY %ld GOLD TO BE RAISED?");           /* 385F */
SPACE_STRING(str_temple_raised_fmt, 20, "%s, YOU ARE RAISED!");                         /* 387E */
SPACE_STRING(str_temple_dust_fmt, 22, "%s, YOU TURN TO DUST!");                         /* 3892 */
SPACE_STRING(str_temple_default_pty, 12, "default.pty");                                /* 38A8 */
SPACE_STRING(str_poi_dwarven_citadel, 16, "DWARVEN CITADEL");                           /* 38B4 */
SPACE_STRING(str_poi_neogi_meeting, 14, "NEOGI MEETING");                               /* 38C4 */
SPACE_STRING(str_hall_no_invitation, 31, "YOU DO NOT HAVE AN INVITATION.");             /* 38D2 */
SPACE_STRING(str_hall_no_rewards, 32, "YOU HAVEN'T EARNED ANY REWARDS.");               /* 38F1 */
SPACE_STRING(str_hall_wrong_planet, 41, "THIS IS THE WRONG PLANET FOR THE REWARD.");    /* 3911 */
SPACE_STRING(str_hall_other_port, 44, "THIS REWARD CAN BE PAYED AT THE OTHER PORT,");   /* 393A */
SPACE_STRING(str_hall_reward_paid_fmt, 48,
             "WE GLADLY PAY YOU %ld GOLD, FOR A JOB WELL DONE");               /* 3966 */
SPACE_STRING(str_hall_marque_have_fmt, 25, "YOU ALREADY HAVE ONE %s.");        /* 3996 */
SPACE_STRING(str_hall_madame, 7, "MADAME");                                    /* 39AF */
SPACE_STRING(str_hall_sir, 4, "SIR");                                          /* 39B6 */
SPACE_STRING(str_hall_marque_poor, 36, "YOU CANNOT AFFORD A LETTER OF MARK."); /* 39BA */
SPACE_STRING(str_hall_marque_price_fmt, 28, "A LETTER IS %ld GP, BUY IT?");    /* 39DE */
SPACE_STRING(str_hall_more_experienced, 46,
             "WE ARE LOOKING FOR MORE EXPERIENCED CAPTAINS."); /* 39FA */

// The cures of the temple's actions 3-6 (CP_270 D-1, C-2): the condition each clears (3430, read
// by the original as str_census_default_crw + 0Bh + action), its name (3434) and its price (3444).
enum { CURES = 4 };
static const uint8_t g_temple_cure_conditions[CURES] = {5, 4, 0x22, 3}; /* 3430 */
_Static_assert(sizeof g_temple_cure_conditions / sizeof g_temple_cure_conditions[0] == CURES,
               "3430");
static const char *const g_temple_cure_names[CURES] = {
    str_cond_diseased, str_cond_poisoned, str_cond_paralysed, str_cond_petrified}; /* 3434 */
_Static_assert(sizeof g_temple_cure_names / sizeof g_temple_cure_names[0] == CURES, "3434");
static const int32_t g_temple_cure_prices[CURES] = {500, 1000, 750, 3000}; /* 3444 */
_Static_assert(sizeof g_temple_cure_prices / sizeof g_temple_cure_prices[0] == CURES, "3444");

// The constants (CP_270 F-1 to F-14): the boxes' colour and lengths, the loan's divisor, the
// temple's actions, prices and hit points, CON's index, the officers, the audience's stages,
// briefings and points, the hall's actions and the missions' marks, the reward's prestige, the
// letter's price and prestige.
enum {
    COLOR_BOX = 0x20,
    BANK_LEN = 9,
    HEAL_LEN = 6,
    HEAL_TEXT = 12,
    LOAN_DIV = 15,
    ACTION_LOAN = 1,
    ACTION_DEPOSIT = 2,
    ACTION_WITHDRAW = 3,
    ACTION_BLESS = 1,
    ACTION_HEAL = 2,
    ACTION_CURE_FIRST = 3,
    ACTION_CURE_LAST = 6,
    ACTION_RESTORE = 7,
    ACTION_RAISE = 8,
    BLESS_PRICE = 100,
    HEAL_PRICE = 10,
    RESTORE_PRICE = 10000,
    RAISE_PRICE = 1000,
    HP_DEAD = -10,
    HP_RAISED = 1,
    CON = 3,
    OFFICERS = 10,
    PICKED_NONE = -1,
    INVITE_PLANET = 6,
    INVITE_YES = 7,
    STAGE_CITADEL = 2,
    STAGE_NEOGI = 4,
    CITADEL_X = 10745,
    CITADEL_Y = -2456,
    NEOGI_X = 312,
    NEOGI_Y = 10617,
    ACTION_TAXES = 1,
    ACTION_AUDIENCE = 2,
    ACTION_MISSION = 3,
    ACTION_REWARD = 4,
    ACTION_MARQUE = 5,
    ACTION_MISSION2 = 6,
    MISSION_MODE = 1,
    MISSION_MODE2 = 2,
    STATE_DONE = 8,
    MISSIONS = 36,
    MARK_USED = 7,
    REWARD_PRESTIGE = 2,
    PRESTIGE_MAX = 110,
    MARQUE_PRESTIGE = 100,
    MARQUE_TIMES = 10,
    MARQUE_BASE = 10000
};
_Static_assert(sizeof g_world.game.mission.done == MISSIONS, "+1334");
enum { POIS = sizeof g_world.game.pois / sizeof g_world.game.pois[0] };
_Static_assert(POIS == 15, "pois");
_Static_assert(sizeof g_world.game.crew_hp / sizeof g_world.game.crew_hp[0] >= OFFICERS, "crew_hp");
_Static_assert(sizeof g_party.crew / sizeof g_party.crew[0] == OFFICERS, "crew");

// A member's name copied NUL-ended (CP_270 F-15; CP_152 D-5).
enum { NAME_SIZE = sizeof g_party.crew[0].name };

static void town_name(char out[NAME_SIZE + 1], const CHARACTER *c)
{
    memcpy(out, c->name, NAME_SIZE);
    out[NAME_SIZE] = '\0';
}

// A byte, a word and a long as the original's signed values, without an implementation-defined
// conversion; a + b, a - b and a * b in 32 bits, as add/adc, sub/sbb and LXMUL@ wrap; a / b as
// Borland's LDIV@, truncating (CP_270 D-1; sf3_port.c's, CP_268 D-1). No caller divides by 0.
static int8_t town_s8(uint8_t v) { return v < 0x80u ? (int8_t)v : (int8_t)(-(int)(uint8_t)~v - 1); }
static int16_t town_s16(uint16_t v) { return v < 0x8000u ? (int16_t)v : (int16_t)(v - 0x10000L); }
static int32_t town_s32(uint32_t v) { return v < 0x80000000u ? (int32_t)v : -(int32_t)~v - 1; }
static int32_t town_add(int32_t a, int32_t b) { return town_s32((uint32_t)a + (uint32_t)b); }
static int32_t town_sub(int32_t a, int32_t b) { return town_s32((uint32_t)a - (uint32_t)b); }
static int32_t town_mul(int32_t a, int32_t b) { return town_s32((uint32_t)a * (uint32_t)b); }
static int32_t town_ldiv(int32_t a, int32_t b)
{
    return town_s32((uint32_t)(uint64_t)((int64_t)a / (int64_t)b));
}

// The amount an input box's text gives: atol's long (32 bits under both compilers), signed.
static int32_t town_amount(const char *text) { return town_s32((uint32_t)atol(text)); }

// g_sprintf_buf formatted with one long and shown in 20h.
static void town_box_long(const char *fmt, int32_t value)
{
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, fmt, (long)value);
    gui_message_box(g_sprintf_buf, COLOR_BOX, 0, 0);
}

// g_sprintf_buf formatted with a member's name and shown in 20h.
static void town_box_name(const char *fmt, const CHARACTER *c)
{
    char name[NAME_SIZE + 1];
    town_name(name, c);
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, fmt, name);
    gui_message_box(g_sprintf_buf, COLOR_BOX, 0, 0);
}

// g_sprintf_buf formatted with a member's name and a long, then the confirm box in 20h: its result.
static int16_t town_confirm_name(const char *fmt, const CHARACTER *c, int32_t value)
{
    char name[NAME_SIZE + 1];
    town_name(name, c);
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, fmt, name, (long)value);
    return gui_confirm_box(g_sprintf_buf, COLOR_BOX);
}

// ------------------------------------------------------------------------------- the bank

// CP_270 F-1: APPLY FOR LOAN.
static void town_bank_loan(int16_t esc_result)
{
    ROL *l = &g_sf3.port_ledger;
    CHARACTER *capt = &g_party.crew[0];
    if (l->loan != 0) {
        town_box_long(str_bank_owe_loan_fmt, l->loan);
        return;
    }
    int32_t limit = town_ldiv(ship_assets_value(&g_world), LOAN_DIV);
    if (limit == 0) {
        // Unreachable: ship_assets_value is at least 1000 (CP_270 C-6, R-1); ported as code.
        gui_message_box(str_bank_no_collateral, COLOR_BOX, 0, 0);
        return;
    }
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_bank_ld_fmt, (long)limit);
    if (gui_input_box(g_sprintf_buf, COLOR_BOX, str_bank_borrow_prompt, BANK_LEN, esc_result) ==
        0) {
        return;
    }
    int32_t amount = town_amount(g_sprintf_buf);
    if (amount > limit) {
        gui_message_box(str_bank_cant_loan, COLOR_BOX, 0, 0);
        return;
    }
    if (amount <= 0) {
        return;
    }
    l->loan = amount;
    l->month_year = g_world.dgroup.year;
    l->month_day = g_world.dgroup.day;
    l->loan_months = 0;
    capt->gold = town_add(capt->gold, amount);
    town_box_long(str_bank_loan_fmt, amount);
}

// CP_270 F-2: MAKE DEPOSIT, a loan's payment first. A payment that is refused, of 0 or less, or
// not offered falls into the deposit box (GD:RL-1).
static void town_bank_deposit(int16_t esc_result)
{
    ROL *l = &g_sf3.port_ledger;
    CHARACTER *capt = &g_party.crew[0];
    if (capt->gold == 0) {
        gui_message_box(str_bank_no_money, COLOR_BOX, 0, 0);
        return;
    }
    bool paid = false;
    if (l->loan != 0) {
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_bank_make_payment_fmt, (long)l->loan);
        if (gui_confirm_box(g_sprintf_buf, COLOR_BOX) != 0) {
            snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_bank_ld_fmt,
                     (long)(capt->gold > l->loan ? l->loan : capt->gold));
            if (gui_input_box(g_sprintf_buf, COLOR_BOX, str_bank_payment_title, BANK_LEN,
                              esc_result) != 0) {
                int32_t amount = town_amount(g_sprintf_buf);
                if (amount > capt->gold) {
                    gui_message_box(str_bank_not_enough_gold, COLOR_BOX, 0, 0);
                } else if (amount > 0) {
                    paid = true;
                    if (amount > l->loan) {
                        amount = l->loan;
                    }
                    capt->gold = town_sub(capt->gold, amount);
                    l->loan = town_sub(l->loan, amount);
                    town_box_long(str_bank_now_owe_fmt, l->loan);
                    if (l->loan == 0) {
                        l->loan_months = 0;
                    }
                }
            }
        }
    }
    if (paid) {
        return;
    }
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_bank_ld_fmt, (long)capt->gold);
    if (gui_input_box(g_sprintf_buf, COLOR_BOX, str_bank_deposit_title, BANK_LEN, esc_result) ==
        0) {
        return;
    }
    int32_t amount = town_amount(g_sprintf_buf);
    if (amount > capt->gold) {
        gui_message_box(str_bank_not_enough_gold, COLOR_BOX, 0, 0);
        return;
    }
    if (amount <= 0) {
        return;
    }
    capt->gold = town_sub(capt->gold, amount);
    l->deposit = town_add(l->deposit, amount);
    town_box_long(str_bank_deposit_fmt, amount);
}

// CP_270 F-3: MAKE WITHDRAWL.
static void town_bank_withdraw(int16_t esc_result)
{
    ROL *l = &g_sf3.port_ledger;
    CHARACTER *capt = &g_party.crew[0];
    if (l->deposit == 0) {
        gui_message_box(str_bank_empty, COLOR_BOX, 0, 0);
        return;
    }
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_bank_ld_fmt, (long)l->deposit);
    if (gui_input_box(g_sprintf_buf, COLOR_BOX, str_bank_withdraw_title, BANK_LEN, esc_result) ==
        0) {
        return;
    }
    int32_t amount = town_amount(g_sprintf_buf);
    if (amount > l->deposit) {
        gui_message_box(str_bank_not_enough_in_bank, COLOR_BOX, 0, 0);
        return;
    }
    if (amount <= 0) {
        return;
    }
    capt->gold = town_add(capt->gold, amount);
    l->deposit = town_sub(l->deposit, amount);
    town_box_long(str_bank_withdraw_fmt, amount);
}

// TA-1.0.1.9 §4.1, §4.4 (CP_270 D-2; F-1 to F-3, F-16): the bank on port_ledger and the captain's
// gold. 1 APPLY FOR LOAN: a loan (either word) "YOU OWE %ld ON YOUR LOAN."; else the limit
// ship_assets_value() / 15 (0: the collateral box) prefilled in the box (length 9; ESC esc_result,
// the DI the original's caller holds: AD-5); an amount above the limit (signed 32) "SORRY, WE
// CAN'T LOAN YOU THAT MUCH.", 0 or less nothing, else the loan, today's month date, loan_months 0,
// the gold + the amount (wrapping) and "YOU NOW HAVE A LOAN OF %ld GP.". 2 MAKE DEPOSIT: no gold
// (both words) "YOU HAVE NO MONEY TO DEPOSIT."; with a loan "YOU HAVE A LOAN OF %ld, MAKE
// PAYMENT?" and OK the payment box prefilled with the smaller of the gold and the loan: above the
// gold "YOU DO NOT HAVE THAT MUCH GOLD.", 0 or less nothing, else capped at the loan, paid,
// "YOUR NOW OWE %ld GP." and loan_months 0 for a loan repaid; without a payment made (no loan, NO,
// CANCEL, the refusal, 0 or less) the deposit box prefilled with the gold: above it the same
// refusal, 0 or less nothing, else the gold to the deposit and "YOU DEPOSIT %ld GOLD.". 3 MAKE
// WITHDRAWL: no deposit "YOU HAVE NO MONEY IN THE BANK."; else the box prefilled with the deposit:
// above it "YOU DO NOT HAVE THAT MUCH IN THE BANK.", 0 or less nothing, else the deposit to the
// gold and "YOU WITHDRAW %ld GOLD.". Any other action nothing. No save-under record (AD-12).
// Original: SF3 bank_action (OVL27:0000)
void bank_action(int16_t action, int16_t esc_result)
{
    SJ_TRACE_FN();
    switch (action) {
    case ACTION_LOAN:
        town_bank_loan(esc_result);
        return;
    case ACTION_DEPOSIT:
        town_bank_deposit(esc_result);
        return;
    case ACTION_WITHDRAW:
        town_bank_withdraw(esc_result);
        return;
    default:
        return;
    }
}

// ----------------------------------------------------------------------------- the temple

// CP_270 F-4: BLESS, which takes only the captain's 100 gold (GD:RL-1, §13).
static void town_bless(void)
{
    if (gui_confirm_box(str_temple_bless_prompt, COLOR_BOX) == 0) {
        return;
    }
    CHARACTER *capt = &g_party.crew[0];
    if (capt->gold < BLESS_PRICE) {
        town_box_name(str_temple_bless_poor_fmt, capt);
        return;
    }
    capt->gold = town_sub(capt->gold, BLESS_PRICE);
    town_box_name(str_temple_blessed_fmt, capt);
}

// CP_270 F-5: HEAL WOUNDS, 10 gold a point entered (GD:RL-1, §13), the amount the low word of the
// text's long and the hit points a 16-bit sum.
static void town_heal(int16_t esc_result)
{
    int16_t m = crew_select(g_party.crew, str_temple_select_heal, 0);
    if (m == PICKED_NONE) {
        return;
    }
    CHARACTER *c = &g_party.crew[m];
    if (c->hp == c->hp_max) {
        town_box_name(str_temple_not_injured_fmt, c);
        return;
    }
    if (c->hp <= HP_DEAD) {
        town_box_name(str_temple_dead_fmt, c);
        return;
    }
    if (c->gold < HEAL_PRICE) {
        town_box_name(str_temple_heal_poor_fmt, c);
        return;
    }
    int32_t need = town_s16((uint16_t)((uint16_t)c->hp_max - (uint16_t)c->hp));
    int32_t afford = town_ldiv(c->gold, HEAL_PRICE);
    char text[HEAL_TEXT];
    snprintf(text, sizeof text, str_bank_ld_fmt, (long)(need <= afford ? need : afford));
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_temple_heal_points_fmt, (long)need,
             (long)afford);
    if (gui_input_box(text, COLOR_BOX, g_sprintf_buf, HEAL_LEN, esc_result) == 0) {
        return;
    }
    int32_t amount = town_s16((uint16_t)(uint32_t)atol(text));
    if (amount <= 0) {
        return;
    }
    if (amount > afford) {
        amount = afford;
    }
    c->gold = town_sub(c->gold, town_mul(amount, HEAL_PRICE));
    c->hp = town_s16((uint16_t)((uint16_t)c->hp + (uint16_t)amount));
    if (c->hp > c->hp_max) {
        c->hp = c->hp_max;
    }
    g_world.game.crew_hp[m] = c->hp;
}

// CP_270 F-6: the cures of actions 3-6, each its condition, name and price.
static void town_cure(int16_t action)
{
    int16_t m = crew_select(g_party.crew, str_temple_select_cure, 0);
    if (m == PICKED_NONE) {
        return;
    }
    CHARACTER *c = &g_party.crew[m];
    int k = action - ACTION_CURE_FIRST;
    int16_t condition = g_temple_cure_conditions[k];
    if (char_has_condition(c, condition) == 0) {
        char name[NAME_SIZE + 1];
        town_name(name, c);
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_temple_is_not_fmt, name,
                 g_temple_cure_names[k]);
        gui_message_box(g_sprintf_buf, COLOR_BOX, 0, 0);
        return;
    }
    int32_t price = g_temple_cure_prices[k];
    if (c->gold < price) {
        town_box_name(str_temple_cure_poor_fmt, c);
        return;
    }
    if (town_confirm_name(str_temple_cure_pay_fmt, c, price) != 0) {
        char_condition_clear(c, condition);
        c->gold = town_sub(c->gold, price);
    }
}

// CP_270 F-7: RESTORE LOST LEVELS at the level xp_copy gives, 10000 gold a level.
static void town_restore(void)
{
    int16_t m = crew_select(g_party.crew, str_temple_select_restore, 0);
    if (m == PICKED_NONE) {
        return;
    }
    CHARACTER *c = &g_party.crew[m];
    if (c->xp_copy <= c->xp) {
        town_box_name(str_temple_not_drained_fmt, c);
        return;
    }
    int16_t level = level_for_experience(c->class_bits, c->xp_copy);
    int32_t cost = town_mul(level, RESTORE_PRICE);
    if (c->gold < cost) {
        town_box_name(str_temple_restore_poor_fmt, c);
        return;
    }
    if (town_confirm_name(str_temple_restore_pay_fmt, c, cost) != 0) {
        c->gold = town_sub(c->gold, cost);
        c->hp_max = c->hp_copy;
        c->level = (uint8_t)level;
        c->xp = c->xp_copy;
    }
}

// CP_270 F-8: RAISE DEAD at 1000 gold a level; CON 1 or less turns to dust (GD:RL-1, §13).
static void town_raise(void)
{
    int16_t m = crew_select(g_party.crew, str_temple_select_raise, 0);
    if (m == PICKED_NONE) {
        return;
    }
    CHARACTER *c = &g_party.crew[m];
    if (c->hp > HP_DEAD) {
        town_box_name(str_temple_not_dead_fmt, c);
        return;
    }
    int32_t cost = town_mul(c->level, RAISE_PRICE);
    if (c->gold < cost) {
        town_box_name(str_temple_raise_poor_fmt, c);
        return;
    }
    if (town_confirm_name(str_temple_raise_pay_fmt, c, cost) == 0) {
        return;
    }
    c->gold = town_sub(c->gold, cost);
    if (c->abilities3[CON] > 1) {
        c->hp = HP_RAISED;
        c->abilities3[CON] = (uint8_t)(c->abilities3[CON] - 1u);
        c->abilities2[CON] = c->abilities3[CON];
        c->abilities[CON] = c->abilities3[CON];
        town_box_name(str_temple_raised_fmt, c);
    } else {
        c->hp = HP_DEAD;
        c->hp_copy = 0;
        c->hp_max = HP_DEAD;
        town_box_name(str_temple_dust_fmt, c);
    }
}

// TA-1.0.1.9 §4.1, §4.4 (CP_270 D-3; F-4 to F-8, F-15, F-16, C-2): the temple's action by the
// original's jump table: 1 BLESS ("BLESS YOU SHIP AND CREW? (100GP)": the captain's 100 gold,
// signed, or "%s, YOU CANNOT AFFORD A BLESSING."; nothing else changes); 2 HEAL WOUNDS (the crew
// picker; "NOT INJURED" at hp_max, "DEAD" below -9, "CANNOT AFFORD OUR SERVICES" under 10 gold;
// the box, length 6, ESC esc_result (AD-5), prefilled with the smaller of the need and gold / 10:
// the low word of its amount, 0 or less nothing, capped at gold / 10, 10 gold a point, the hit
// points a 16-bit sum at most hp_max, crew_hp the member's); 3-6 the cures (the member's condition
// or "%s IS NOT %s.", its price or "CANNOT AFFORD TO BE CURED.", "%s, PAY %ld FOR CURE?": cleared
// and paid); 7 RESTORE LOST LEVELS (xp_copy above xp, else "NOT BEEN DRAINED"; the level
// xp_copy gives x 10000; hp_max, level and xp restored); 8 RAISE DEAD (hp -10 or less, else "NOT
// DEAD"; level x 1000; CON above 1 hp 1 and CON - 1 in all three copies, else dust: hp and hp_max
// -10, hp_copy 0). The member pays from its own gold, each test signed 32. Every path, any other
// action and the picker's -1 included, ends with crew_hp[0..9] the officers' hp and DEFAULT.PTY
// written. Names are copied NUL-ended. It pushes no save-under record (AD-12).
// Original: SF3 temple_action (OVL27:0472)
void temple_action(int16_t action, int16_t esc_result)
{
    SJ_TRACE_FN();
    switch (action) {
    case ACTION_BLESS:
        town_bless();
        break;
    case ACTION_HEAL:
        town_heal(esc_result);
        break;
    case ACTION_CURE_FIRST:
    case ACTION_CURE_FIRST + 1:
    case ACTION_CURE_FIRST + 2:
    case ACTION_CURE_LAST:
        town_cure(action);
        break;
    case ACTION_RESTORE:
        town_restore();
        break;
    case ACTION_RAISE:
        town_raise();
        break;
    default:
        break;
    }
    for (int i = 0; i < OFFICERS; i++) {
        g_world.game.crew_hp[i] = g_party.crew[i].hp;
    }
    party_write(&g_party, str_temple_default_pty);
}

// ------------------------------------------------------------------------------- the hall

// TA-1.0.1.9 §4.4, §4.11 (a rule function on w; CP_270 D-4, F-9): 7 when docked at planet 6 (a
// byte) in story stage 2 or 4 (a word), else 0. It reads only w's dock_planet and story_stage.
// Original: SF3 governor_invitation (OVL27:0CEE)
int16_t governor_invitation(World *w)
{
    SJ_TRACE_FN();
    const WorldDgroup *d = &w->dgroup;
    if (d->dock_planet == INVITE_PLANET &&
        (d->story_stage == STAGE_CITADEL || d->story_stage == STAGE_NEOGI)) {
        return INVITE_YES;
    }
    return 0;
}

// CP_270 F-10: the first of the 15 points whose sys_x or sys_y (each 32-bit) is 0, else the 15th
// (GD:RL-1, §13: overwritten), at sys (sys_x, sys_y), its cells and place 0, named name (its NUL;
// the name's rest kept). GD:RL-4 (CP_167 C-4): the index is tested before a point's words, where
// the original read a 16th record's; both of that read's outcomes give the 15th.
static void town_poi_add(int32_t sys_x, int32_t sys_y, const char *name, size_t size)
{
    int i = 0;
    while (i < POIS && g_world.game.pois[i].pos.sys_x != 0 && g_world.game.pois[i].pos.sys_y != 0) {
        i++;
    }
    if (i == POIS) {
        i = POIS - 1;
    }
    MAP_POI *p = &g_world.game.pois[i];
    p->pos.sys_x = sys_x;
    p->pos.sys_y = sys_y;
    p->pos.cell_x = 0;
    p->pos.cell_y = 0;
    p->pos.x = 0;
    p->pos.y = 0;
    memcpy(p->name, name, size);
}

// TA-1.0.1.9 §4.4 (CP_270 D-5; F-10, F-16): story stage 2: briefing_show(2), the stage + 1
// (16-bit), story_arg 0, the point "DWARVEN CITADEL" at sys (10745, -2456), mda_start(anim); then,
// on the stage as it now is, 4: briefing_show(4), the stage + 1, story_arg and story_trigger 0,
// "NEOGI MEETING" at sys (312, 10617), mda_start(anim). Each point takes the first slot whose sys_x
// or sys_y is 0, or the 15th when none is (GD:RL-1, §13). anim is never NULL: building_screen's
// load is FATAL_PORT first (CP_267 F-7). It pushes no save-under record (AD-12).
// Original: SF3 governor_audience (OVL27:0D0F)
void governor_audience(MDA_ANIM *anim)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &g_world.dgroup;
    if (d->story_stage == STAGE_CITADEL) {
        briefing_show(STAGE_CITADEL);
        d->story_stage = town_s16((uint16_t)((uint16_t)d->story_stage + 1u));
        d->story_arg = 0;
        town_poi_add(CITADEL_X, CITADEL_Y, str_poi_dwarven_citadel, sizeof str_poi_dwarven_citadel);
        mda_start(anim);
    }
    if (d->story_stage == STAGE_NEOGI) {
        briefing_show(STAGE_NEOGI);
        d->story_stage = town_s16((uint16_t)((uint16_t)d->story_stage + 1u));
        d->story_arg = 0;
        d->story_trigger = 0;
        town_poi_add(NEOGI_X, NEOGI_Y, str_poi_neogi_meeting, sizeof str_poi_neogi_meeting);
        mda_start(anim);
    }
}

// CP_270 F-12, F-14: COLLECT REWARD.
static void town_reward(void)
{
    MISSION *m = &g_world.game.mission;
    const WorldDgroup *d = &g_world.dgroup;
    CHARACTER *capt = &g_party.crew[0];
    if (m->reward == 0 || (m->state & STATE_DONE) == 0) {
        gui_message_box(str_hall_no_rewards, COLOR_BOX, 0, 0);
        return;
    }
    if (m->pay_planet != d->dock_planet) {
        gui_message_box(str_hall_wrong_planet, COLOR_BOX, 0, 0);
        return;
    }
    if (m->pay_port != d->dock_port_button) {
        gui_message_box(str_hall_other_port, COLOR_BOX, 0, 0);
        return;
    }
    week_mission_pick(&g_world, &g_sf3, &g_rand);
    capt->gold = town_add(capt->gold, m->reward);
    capt->xp = town_add(capt->xp, m->reward);
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_hall_reward_paid_fmt, (long)m->reward);
    m->reward = 0;
    // [DR-1.0.1 #270] GD:PD-48 (TA:§4.4; CP_270 D-6): the mark goes to done[active - 1], the entry
    // used, where the original wrote done[active]. TA-1.0.1.8 AD-17 (c) (CP_270 F-14, C-7): active
    // 0 or above 36, which the shipped game cannot form, would write outside done: FATAL_PORT.
    if (m->active == 0 || m->active > MISSIONS) {
        proc_fatal(FATAL_PORT, 0, "hall_action");
    }
    m->done[m->active - 1] = MARK_USED;
    m->active = 0;
    gui_message_box(g_sprintf_buf, COLOR_BOX, 0, 0);
    capt->prestige = town_s8((uint8_t)((uint8_t)capt->prestige + REWARD_PRESTIGE));
    capt->prestige = town_s8((uint8_t)((uint8_t)capt->prestige + (uint8_t)(uint16_t)m->prestige));
    if (capt->prestige > PRESTIGE_MAX) {
        capt->prestige = PRESTIGE_MAX;
    }
}

// CP_270 F-13: the letter of marque.
static void town_marque(void)
{
    ROL *l = &g_sf3.port_ledger;
    CHARACTER *capt = &g_party.crew[0];
    if (l->marque != 0) {
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_hall_marque_have_fmt,
                 capt->gender == 0 ? str_hall_sir : str_hall_madame);
        gui_message_box(g_sprintf_buf, COLOR_BOX, 0, 0);
        return;
    }
    if (capt->prestige <= MARQUE_PRESTIGE) {
        gui_message_box(str_hall_more_experienced, COLOR_BOX, 0, 0);
        return;
    }
    int16_t taxes = town_s16(
        (uint16_t)((uint16_t)l->air_tax + (uint16_t)l->moorage_tax + (uint16_t)l->cargo_tax));
    int32_t price = town_add(town_mul(taxes, MARQUE_TIMES), MARQUE_BASE);
    if (price > capt->gold) {
        gui_message_box(str_hall_marque_poor, COLOR_BOX, 0, 0);
        return;
    }
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_hall_marque_price_fmt, (long)price);
    if (gui_confirm_box(g_sprintf_buf, COLOR_BOX) != 0) {
        l->marque = 1;
        capt->gold = town_sub(capt->gold, price);
    }
}

// TA-1.0.1.9 §4.1, §4.4 (CP_270 D-6; F-11 to F-14, F-16, C-2): the hall's action by the
// original's jump table: 1 PAY TAXES, taxes_pay(esc_result) (the hall's number: AD-5); 2 SEEK
// AUDIENCE WITH GOVERNOR, governor_invitation(&g_world) nonzero governor_audience(anim), else "YOU
// DO NOT HAVE AN INVITATION."; 3 mission_offer(1); 4 COLLECT REWARD: no reward (both words) or
// state bit 3 clear "YOU HAVEN'T EARNED ANY REWARDS.", pay_planet not the dock's "THIS IS THE
// WRONG PLANET FOR THE REWARD.", pay_port not the dock's button "THIS REWARD CAN BE PAYED AT THE
// OTHER PORT,"; else week_mission_pick, the reward to the captain's gold and xp (wrapping), "WE
// GLADLY PAY YOU %ld GOLD, FOR A JOB WELL DONE" formatted, the reward 0, GD:PD-48's mark at
// done[active - 1], active 0, the box, then the prestige + 2 and + mission.prestige's low byte
// (byte wraps), above 110 (signed) 110; 5 the letter of marque: held "YOU ALREADY HAVE ONE %s."
// (SIR for gender 0, else MADAME), prestige 100 or less "WE ARE LOOKING FOR MORE EXPERIENCED
// CAPTAINS.", the price 10000 + 10 x (air + moorage + cargo tax, a 16-bit sum) above the gold "YOU
// CANNOT AFFORD A LETTER OF MARK.", else "A LETTER IS %ld GP, BUY IT?": marque 1 and the gold -
// the price; 6 mission_offer(2); any other nothing. 3, 5 and 6 are kept code (GD:RL-4, §13). The
// decompile's closing gold store is its register tracking, not ported (the original leaves there).
// FATAL_PORT "hall_action" for active 0 or above 36 at the mark (TA-1.0.1.8 AD-17 (c)). It pushes
// no save-under record (AD-12).
// Original: SF3 hall_action (OVL27:0F7A)
void hall_action(int16_t action, MDA_ANIM *anim, int16_t esc_result)
{
    SJ_TRACE_FN();
    switch (action) {
    case ACTION_TAXES:
        taxes_pay(esc_result);
        return;
    case ACTION_AUDIENCE:
        if (governor_invitation(&g_world) != 0) {
            governor_audience(anim);
        } else {
            gui_message_box(str_hall_no_invitation, COLOR_BOX, 0, 0);
        }
        return;
    case ACTION_MISSION:
        mission_offer(MISSION_MODE);
        return;
    case ACTION_REWARD:
        town_reward();
        return;
    case ACTION_MARQUE:
        town_marque();
        return;
    case ACTION_MISSION2:
        mission_offer(MISSION_MODE2);
        return;
    default:
        return;
    }
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
